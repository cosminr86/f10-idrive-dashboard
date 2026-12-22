// SPDX-License-Identifier: GPL-3.0-only
// what HmiMain3D calls to create a Sport page with one app's screen
#ifndef PLATFORM_SPORT_PAGE_SPORT_PAGE_HPP
#define PLATFORM_SPORT_PAGE_SPORT_PAGE_HPP
#include "platform/sport-page/page.hpp"
#include <new>
#include <stdlib.h>

namespace sport_page {
template<class Shown> struct Plugin {
    Shown screen;
    Page page;
    Plugin(bmw::IDispatcher& d, const char* name, const bmw::Bundle& params, const bmw::Bundle& cfg)
        : screen(), page(d, name, params, cfg, screen) {}
};

template<class Shown> bmw::PluginApp* create(bmw::IDispatcher& dispatcher, const char* name,
                                             const bmw::Bundle& params, const bmw::Bundle& cfg) {
    if (!allow()) return 0;
    // operator new ends the whole process when memory runs out
    void* memory = malloc(sizeof(Plugin<Shown>));
    Plugin<Shown>* plugin = memory ? new (memory) Plugin<Shown>(dispatcher, name, params, cfg) : 0;
    if (!plugin || !plugin->page.start()) {
        note("startup failed");
        return 0;
    }
    plugin->page.schedule();
    note("ready");
    return &plugin->page;
}

inline void destroy(bmw::PluginApp* app) {
    // the dispatcher may retain posted tasks past stop
    static_cast<Page*>(app)->close();
}

struct Descriptor {
    unsigned short major, minor;
    const char* name;
    const char* vendor;
    bmw::PluginApp* (*create)(bmw::IDispatcher&, const char*, const bmw::Bundle&, const bmw::Bundle&);
    void (*destroy)(bmw::PluginApp*);
};
}
#endif
