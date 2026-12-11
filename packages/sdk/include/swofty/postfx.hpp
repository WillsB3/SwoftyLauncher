// SPDX-License-Identifier: MIT
#pragma once
#include <windows.h>

#include <cstdint>

// Bytes from an addon's code to its post-process passes. set_data gives one of the addon's passes up to
// 64 KB, which the pass reads every frame from the next one on (data_size() and data_uint() in
// swofty/postfx.hlsli) until the code gives it others: per-frame values a manifest option can't carry, such
// as a camera, positions or lines to draw. The core copies the bytes, so the caller's buffer can go at once.
// A core without the call (older than the launcher this SDK came with) reads as unavailable.

namespace swofty::postfx {

// ok: the pass is running and reads the bytes. no_pass: the bytes are kept, but the pass isn't running (switched off,
// over its GPU budget, or not yet: from an addon's on-load the core may not have read the profile's passes, and the
// bytes wait for them), so code that would otherwise draw the same thing itself can go on doing so. denied: the call
// didn't come from that addon's own DLL. unknown_pass: this profile has no pass of that name for the addon (not in its
// manifest, or the build left it out, e.g. its shader didn't compile). Nothing is kept for denied, unknown_pass,
// invalid or too_big. Anything but ok means the pass draws nothing from these bytes this frame.
enum class Result { ok, no_pass, unavailable, invalid, too_big, denied, unknown_pass };
enum class StockEffect : uint32_t { lens_waterdrops = 0, dry_screen_splats = 1 };

constexpr uint32_t data_max = 64 * 1024;

namespace detail {

using SetDataFn = int (*)(const char *addon_id, const char *pass, const void *data, uint32_t size);

inline SetDataFn set_data_fn()
{
    static SetDataFn fn = [] {
        HMODULE core = GetModuleHandleW(L"swofty_core.dll");
        return core ? reinterpret_cast<SetDataFn>(GetProcAddress(core, "SwoftyCorePostfxSetData")) : nullptr;
    }();
    return fn;
}

}

// The running core takes data for passes.
inline bool available()
{
    return detail::set_data_fn() != nullptr;
}

// Gives the pass `pass` (its "name" in the manifest) of the addon `addon_id` these bytes from the next frame on;
// size 0 takes them away. Call it from the addon's own DLL (swofty\addons\<addon_id>\...), any thread.
inline Result set_data(const char *addon_id, const char *pass, const void *data, uint32_t size)
{
    auto fn = detail::set_data_fn();
    if (!fn)
        return Result::unavailable;
    int r = fn(addon_id, pass, data, size);
    return r == 0    ? Result::ok
           : r == 1  ? Result::no_pass
           : r == -2 ? Result::too_big
           : r == -3 ? Result::denied
           : r == -4 ? Result::unknown_pass
                     : Result::invalid;
}

// Opt in before entering the track. The owned final pass must use an explicit onboard view filter and
// publish nonempty data. ok means the request was accepted; stock remains until the replacement records.
// Pass false to release only this addon's request for this pass. Any eligible request suppresses the draw.
// The core retains stock on unsupported builds and unrecognized draws.
inline Result replace_stock_lens(const char *addon_id, const char *pass, bool enabled)
{
    using Fn = int (*)(const char *, const char *, bool);
    HMODULE core = GetModuleHandleW(L"swofty_core.dll");
    auto fn = core ? reinterpret_cast<Fn>(GetProcAddress(core, "SwoftyCorePostfxReplaceStockLens")) : nullptr;
    if (!fn)
        return Result::unavailable;
    int r = fn(addon_id, pass, enabled);
    return r == 0 ? Result::ok : r == -3 ? Result::denied : r == 1 ? Result::unavailable : Result::invalid;
}

// Uses the owned pass's camera filter and replacement readiness. Target requests are independent.
inline Result replace_stock_effect(const char *addon_id, const char *pass, StockEffect target, bool enabled)
{
    using Fn = int (*)(const char *, const char *, uint32_t, bool);
    HMODULE core = GetModuleHandleW(L"swofty_core.dll");
    auto fn = core ? reinterpret_cast<Fn>(GetProcAddress(core, "SwoftyCorePostfxReplaceStockEffect")) : nullptr;
    if (!fn)
        return target == StockEffect::lens_waterdrops ? replace_stock_lens(addon_id, pass, enabled) : Result::unavailable;
    const int r = fn(addon_id, pass, static_cast<uint32_t>(target), enabled);
    return r == 0 ? Result::ok : r == -3 ? Result::denied : r == 1 ? Result::unavailable : Result::invalid;
}

template <class T> Result set_data(const char *addon_id, const char *pass, const T &value)
{
    return set_data(addon_id, pass, &value, uint32_t(sizeof(T)));
}

inline Result clear_data(const char *addon_id, const char *pass)
{
    return set_data(addon_id, pass, nullptr, 0);
}

}
