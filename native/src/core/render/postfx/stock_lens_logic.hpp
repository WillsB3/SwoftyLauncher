#pragma once
#include "core/render/postfx/view_logic.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace render::postfx {

constexpr uint32_t STOCK_LENS_VIEWS =
    (1u << COCKPIT) | (1u << TCAM) | (1u << TCAM_OFFSET) | (1u << NOSE) | (1u << NOSE_ALT) | (1u << WING);

class StockLensRequests {
    struct Request {
        std::string addon, pass;
        unsigned last_frame = 0;
        uint32_t last_serial = 0;
        bool ready = false;
    };

    static auto find(auto &requests, const std::string &addon, const std::string &pass)
    {
        return std::find_if(requests.begin(), requests.end(),
                            [&](const Request &request) { return request.addon == addon && request.pass == pass; });
    }

public:
    void set(const std::string &addon, const std::string &pass, bool enabled)
    {
        auto it = find(requests, addon, pass);
        if (enabled && it == requests.end())
            requests.push_back({addon, pass});
        else if (!enabled && it != requests.end())
            requests.erase(it);
    }

    void recorded(const std::string &addon, const std::string &pass, unsigned frame, uint32_t serial)
    {
        auto it = find(requests, addon, pass);
        if (it == requests.end())
            return;
        it->ready = true;
        it->last_frame = frame;
        it->last_serial = serial;
    }

    bool eligible(const std::string &addon, const std::string &pass, unsigned frame, uint32_t serial, const When &when,
                  uint32_t view, uint32_t flags, bool valid) const
    {
        if (view >= VIEWS || !(STOCK_LENS_VIEWS & (1u << view)) || !when.views ||
            (flags & (MENU | CUTSCENE | PHOTO | SPECTATING)) || ineligible(when, view, flags, valid))
            return false;
        const auto it = find(requests, addon, pass);
        return it != requests.end() && it->ready && serial == it->last_serial && frame - it->last_frame <= 1;
    }

private:
    std::vector<Request> requests;
};

}
