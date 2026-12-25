// Estimate onboard exposure from the stock Steam 26566308 spray volumes and density atlas.
ByteAddressBuffer wake : register(t0);
Texture2DArray<float2> atlas : register(t1);
SamplerState linear_clamp : register(s0);
ByteAddressBuffer row_count : register(t2);
ByteAddressBuffer instances : register(t3);
ByteAddressBuffer definitions : register(t4);
ByteAddressBuffer previous_film : register(t5);
cbuffer Camera : register(b0) {
    float4 eye_live;
    float4 right_live;
    float4 up_live;
    float4 backwards_live;
};
RWByteAddressBuffer result : register(u1);

static const uint group_count = 32;
static const uint render_stride = 672;
static const uint source_stride = 144;
static const uint definition_stride = 176;

static const uint ray_count = 9;
static const uint scan_limit = 1024;
static const uint candidates_per_group = 3;

groupshared uint best[candidates_per_group];
groupshared float contributions[candidates_per_group * ray_count];
uint count_rows() { return min(10240, row_count.Load(0)); }
uint row_offset(uint index) { return index * render_stride; }
float3 eye() { return eye_live.xyz; }
float3 view_right() { return right_live.xyz; }
float3 view_up() { return up_live.xyz; }
float3 view_forward() { return -backwards_live.xyz; }
uint source_role(uint index) { return instances.Load(index * source_stride + 12); }
float3 source_scale(uint index) { return asfloat(instances.Load3(index * source_stride + 80)); }
float3 definition3(uint offset) { return asfloat(definitions.Load3(offset)); }
uint definition_frame(uint offset) { return definitions.Load(offset + 72); }

struct Box {
    float3 center;
    float3 left;
    float3 up;
    float3 forward;
    float3 low;
    float3 high;
};

float3 load3(uint offset) {
    return asfloat(wake.Load3(offset));
}

Box box_at(uint row) {
    Box box;
    box.center = load3(row + 64);
    box.left = load3(row + 128);
    box.up = load3(row + 96);
    box.forward = load3(row + 80);
    box.low = load3(row + 256);
    box.high = load3(row + 240);
    return box;
}

float3 local_vector(float3 direction, Box box) {
    return float3(dot(direction, box.left), dot(direction, box.up), dot(direction, box.forward));
}

void select_candidates(uint group, uint lane) {
    if (lane < candidates_per_group) best[lane] = 0;
    GroupMemoryBarrierWithGroupSync();
    uint count = count_rows();
    uint slot = lane * group_count + group;
    if (slot < min(count, scan_limit)) {
        uint index = count > scan_limit ? slot * count / scan_limit : slot;
        uint row = row_offset(index);
        uint source_index = wake.Load(row + 140);
        // The captured Steam build allocates 704 authored rows.
        uint role = source_index < 704 ? source_role(source_index) : 0;
        float strength = asfloat(wake.Load(row + 124)) * asfloat(wake.Load(row + 160));
        if ((role == 3 || role == 6 || role == 7) && strength > 0) {
            Box box = box_at(row);
            float3 mid = (box.low + box.high) * .5;
            float3 extent = (box.high - box.low) * .5;
            float3 center = box.center - eye() + mid.x * box.left + mid.y * box.up + mid.z * box.forward;
            float depth = dot(center, view_forward());
            float reach = dot(extent, abs(local_vector(view_forward(), box)));
            float x = max(0, abs(dot(center, view_right())) - dot(extent, abs(local_vector(view_right(), box))));
            float y = max(0, abs(dot(center, view_up())) - dot(extent, abs(local_vector(view_up(), box))));
            if (depth + reach > .5 && depth - reach < 20 &&
                x <= .24 * min(20, depth + reach) && y <= .042 * min(20, depth + reach)) {
                float score = strength * min(2 * reach, 19.5) / (1 + x + 4 * y);
                uint key = (f32tof16(clamp(score, .001, 65504)) << 16) | (index + 1);
                // Insert in descending order. Pass the displaced or losing key
                // down to the next slot. The row index breaks score ties.
                [unroll] for (uint i = 0; i < candidates_per_group; ++i) {
                    uint previous;
                    InterlockedMax(best[i], key, previous);
                    key = min(key, previous);
                }
            }
        }
    }
    GroupMemoryBarrierWithGroupSync();
}


bool clip_box(float3 origin, float3 direction, Box box, out float enter, out float leave) {
    enter = .5;
    leave = 20;
    [unroll] for (uint i = 0; i < 3; ++i) {
        if (abs(direction[i]) < 1e-7) {
            if (origin[i] < box.low[i] || origin[i] > box.high[i]) return false;
        } else {
            float a = (box.low[i] - origin[i]) / direction[i];
            float b = (box.high[i] - origin[i]) / direction[i];
            enter = max(enter, min(a, b));
            leave = min(leave, max(a, b));
        }
    }
    return enter < leave;
}

float density(uint frame, float3 uvw) {
    float2 tile = float2(frame & 7, (frame >> 3) & 7);
    float2 uv = (tile + float2(uvw.x, 1 - uvw.y)) / 8;
    uint layer = (frame >> 6) * 16 + uint(floor(uvw.z * 15 + .5));
    return atlas.SampleLevel(linear_clamp, float3(uv, layer), 0).r;
}

float sample_density(float3 position, float3 scale, float3 low, float3 range, uint frame, float frame_mix) {
    float3 uvw = (position * scale - low) / range;
    if (any(uvw < 0) || any(uvw > 1) || frame >= 256) return 0;
    return lerp(density(frame, uvw), density(min(frame + 1, 255), uvw), frame_mix);
}

float integrate(uint index, float3 ray) {
    uint row = row_offset(index - 1);
    Box box = box_at(row);
    float3 origin = local_vector(eye() - box.center, box);
    float3 direction = local_vector(ray, box);
    float enter, leave;
    if (!clip_box(origin, direction, box, enter, leave)) return 0;
    float strength = asfloat(wake.Load(row + 124)) * asfloat(wake.Load(row + 160));
    uint source = wake.Load(row + 140);
    uint definition = source_role(source) * definition_stride;
    float3 scale = source_scale(source) / max(load3(row + 112), .0001);
    float3 low = definition3(definition + 16);
    float3 range = max(definition3(definition) - low, .0001);
    float animation = asfloat(wake.Load(row + 156));
    uint frame = definition_frame(definition) + uint(animation);
    float a = sample_density(origin + direction * lerp(enter, leave, .25), scale, low, range, frame, frac(animation));
    float b = sample_density(origin + direction * lerp(enter, leave, .75), scale, low, range, frame, frac(animation));
    float sample = .5 * (a + b);
    return (leave - enter) * strength * sample;
}

[numthreads(32, 1, 1)]
void live(uint3 group : SV_GroupID, uint lane : SV_GroupIndex) {
    select_candidates(group.x, lane);
    // Three complete nine-ray fans fit in a single 32-thread group.
    if (lane < candidates_per_group * ray_count) {
        uint index = best[lane / ray_count] & 0xffff;
        uint ray_id = lane % ray_count;
        float x = (int(ray_id % 3) - 1) * .16;
        float y = (int(ray_id / 3) - 1) * .042;
        float3 ray = normalize(view_forward() + x * view_right() + y * view_up());
        contributions[lane] = index ? integrate(index, ray) : 0;
    }
    GroupMemoryBarrierWithGroupSync();
    if (lane >= ray_count) return;
    float value = contributions[lane] + contributions[lane + ray_count] + contributions[lane + 2 * ray_count];
    // Keep the original winning row in the diagnostic slot.
    uint index = best[0] & 0xffff;
    result.Store(4 * (group.x * ray_count + lane), asuint(value));
    if (lane == 0) result.Store(4 * (group_count * ray_count + group.x), index);
    if (group.x == 0 && lane == 0) result.Store(4 * group_count * (ray_count + 1), count_rows());
}

groupshared float3 group_depth[group_count];

[numthreads(32, 1, 1)]
void reduce_live(uint lane : SV_GroupIndex) {
    uint offset = 4 * lane * ray_count;
    group_depth[lane] = (asfloat(result.Load3(offset)) + asfloat(result.Load3(offset + 12)) +
                         asfloat(result.Load3(offset + 24))) / 3;
    GroupMemoryBarrierWithGroupSync();
    // Reduce in parallel so the extra ray fans fit the original time budget.
    [unroll] for (uint step = group_count / 2; step > 0; step >>= 1) {
        if (lane < step) group_depth[lane] += group_depth[lane + step];
        GroupMemoryBarrierWithGroupSync();
    }
    if (lane == 0) {
        float3 depth = group_depth[0];
        uint film_offset = (4 * (group_count * (ray_count + 1) + 1) + 15) & ~15u;
        depth = max(0, depth);
        float total = dot(depth, 1.0.xxx);
        float exposure = 1 - exp2(-.32 * max(0, total / 3 - .08));
        float center = clamp((depth.z - depth.x) / max(total, .001), -1, 1);
        float2 previous = asfloat(previous_film.Load2(0));
        float response = exposure > previous.x ? .16 : .45;
        float2 blend = 1 - exp(-eye_live.w / float2(response, .15));
        float2 film = lerp(previous, float2(exposure, center), blend);
        result.Store4(film_offset, uint4(asuint(film), asuint(exposure), 0x57414b45));
        result.Store3(film_offset + 16, asuint(depth));
    }
}
