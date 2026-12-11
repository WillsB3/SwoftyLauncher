#pragma once
#include "core/render/postfx/view_logic.hpp"
#include "core/render/stock_lens.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace render::postfx {

constexpr uint32_t STOCK_LENS_VIEWS =
    (1u << COCKPIT) | (1u << TCAM) | (1u << TCAM_OFFSET) | (1u << NOSE) | (1u << NOSE_ALT) | (1u << WING);

class StockLensRequests {
    struct Request {
        std::string addon, pass;
        StockEffect target;
        unsigned last_frame = 0;
        uint32_t last_serial = 0;
        bool ready = false;
    };

    static auto find(auto &requests, const std::string &addon, const std::string &pass, StockEffect target)
    {
        return std::find_if(requests.begin(), requests.end(), [&](const Request &request) {
            return request.addon == addon && request.pass == pass && request.target == target;
        });
    }

public:
    void set(const std::string &addon, const std::string &pass, bool enabled, StockEffect target = StockEffect::lens_waterdrops)
    {
        auto it = find(requests, addon, pass, target);
        if (enabled && it == requests.end())
            requests.push_back({addon, pass, target});
        else if (!enabled && it != requests.end())
            requests.erase(it);
    }

    void recorded(const std::string &addon, const std::string &pass, unsigned frame, uint32_t serial)
    {
        for (auto &request : requests)
            if (request.addon == addon && request.pass == pass) {
                request.ready = true;
                request.last_frame = frame;
                request.last_serial = serial;
            }
    }

    bool eligible(const std::string &addon, const std::string &pass, unsigned frame, uint32_t serial, const When &when,
                  uint32_t view, uint32_t flags, bool valid, StockEffect target = StockEffect::lens_waterdrops) const
    {
        if (view >= VIEWS || !(STOCK_LENS_VIEWS & (1u << view)) || !when.views ||
            (flags & (MENU | CUTSCENE | PHOTO | SPECTATING)) || ineligible(when, view, flags, valid))
            return false;
        const auto it = find(requests, addon, pass, target);
        return it != requests.end() && it->ready && serial == it->last_serial && frame - it->last_frame <= 1;
    }

private:
    std::vector<Request> requests;
};

}
