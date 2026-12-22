// SPDX-License-Identifier: GPL-3.0-only
// page lifecycle harness for every Sport app; include it first, then the screen, then TEST_SPORT_FILES
#ifndef PLATFORM_SPORT_PAGE_TEST_HMI_HOST_HPP
#define PLATFORM_SPORT_PAGE_TEST_HMI_HOST_HPP
#define PLATFORM_SPORT_PAGE_LAUNCH_HPP
#define SPORT_PROOF_MS 300
#define RAM3_APPS_NOTICE "missing/notice"
#define SPORT_DRAW_PROOF_MS 400
#define RAM3_SPORT_WANT "test-sport-want"
#define RAM3_SPORT_DID "test-sport-did"
#define RAM3_SPORT_LOADED "test-sport-loaded"
#define RAM3_SPORT_PAGE_LOG "test-sport-page-log"
#include "platform/sport-page/sport-page.hpp"
#include <assert.h>
#include <atomic>

#define TEST_SPORT_FILES(library, tag)                                                                      \
    const sport_page::Files sport_page::files = SPORT_PAGE_FILES(".", library, RAM3_SPORT_WANT, RAM3_SPORT_DID, \
        RAM3_SPORT_LOADED, RAM3_SPORT_PAGE_LOG, "test-sport-reader-log", tag)

namespace bmw {
class IDispatcher {};
class Bundle {};
static FocusHandler focus, refresh;
static std::atomic<Runnable*> queue(0);
static CdsDelegate rpm, road;
struct Property {
    char name[64];
    unsigned interval_ms, gets;
    CdsDelegate handler;
};
static Property properties[12];
static unsigned requests, speedRequests, subscriptions, expected = 4;

template<class T> BasicString<T>::BasicString(const T* text) : characters_(const_cast<T*>(text)) {}
template<class T> BasicString<T>::~BasicString() {}
Parcel::Parcel() : storage_() {}
Parcel::Parcel(bool value) : storage_() { storage_[0] = value; }
bool Parcel::readBool(bool& state) const { state = storage_[0] != 0; return true; }
PluginApp::PluginApp(IDispatcher&, BasicString<char>, const Bundle&, const Bundle&) {}
PluginApp::~PluginApp() {}
bool PluginApp::start() { return true; }
void PluginApp::stop() {}
void PluginApp::addHandler(unsigned state, unsigned, const FocusHandler& handler) {
    if (state == 10) focus = handler;
}
void PluginApp::post(Runnable* task, unsigned delay_ms) {
    // A wall clock jump would strand any delayed refresh in the BMW queue.
    if (!delay_ms) assert(!queue.exchange(task));
}
// the real framework drops a reply whose property was never subscribed
void PluginApp::cdsGetPropertyAsync(BasicString<char>& name, const CdsDelegate& delegate) {
    assert(subscriptions == expected);
    if (expected == 1) assert(!strcmp(name.data(), "driving.speedActual"));
    unsigned i = 0;
    while (i < subscriptions && strcmp(properties[i].name, name.data())) ++i;
    assert(i < subscriptions && properties[i].handler.object == delegate.object);
    ++properties[i].gets;
    if (!strcmp(name.data(), "engine.RPMSpeed")) ++requests;
    if (!strcmp(name.data(), "driving.speedActual")) ++speedRequests;
}
void PluginApp::cdsAddPropertyChangedEventHandler(BasicString<char>& name, unsigned ms, const CdsDelegate& delegate) {
    assert(subscriptions < 12);
    Property& prop = properties[subscriptions];
    snprintf(prop.name, sizeof prop.name, "%s", name.data());
    prop.handler = delegate;
    prop.interval_ms = ms;
    prop.gets = 0;
    if (!strcmp(name.data(), "engine.RPMSpeed")) rpm = delegate;
    if (!strcmp(name.data(), "driving.speedActual")) road = delegate;
    ++subscriptions;
}
static void setFocus(bool active) {
    assert(focus.function(focus.object, Parcel(active)));
}
static void dispatch() {
    for (unsigned i = 0; i < 200 && !queue.load(); ++i) usleep(10000);
    Runnable* task = queue.exchange(0);
    assert(task);
    task->run();
}
}

namespace sport_page {
static unsigned readers, programs;
// the page ties its proofs to the library file it was loaded from
static void library(const char* contents) {
    unlink(files.library);
    const int fd = open(files.library, O_WRONLY | O_CREAT | O_EXCL, 0644);
    assert(fd >= 0 && write(fd, contents, strlen(contents)) == ssize_t(strlen(contents)) && !close(fd));
}
static pid_t launch(const char* program) {
    ++(program == files.reader ? readers : programs);
    return 9;
}
static bool alive(pid_t) { return false; }
}

namespace bmw {
static unsigned calls, rejected, id, models[258];
static bool blur;
static unsigned rejectModel;
ImageID::ImageID(unsigned value) { id = value; }
bool PluginApp::updateModel(unsigned model, const ImageID&) {
    assert(model >= 32 && model <= 257);
    ++calls;
    if (blur) setFocus(false);
    if (model == rejectModel) return false;
    if (rejected) return --rejected, false;
    models[model] = id;
    return true;
}
void PluginApp::addHandler(unsigned action, const FocusHandler& flag) { if (action == 21) refresh = flag; }
bool PluginApp::updateModel(unsigned, const char*) { return true; }
void PluginApp::triggerEvent(unsigned) {}
void PluginApp::triggerEvent(unsigned, const Parcel&) {}
static inline void sample(int value, bool speed = false) {
    char text[64];
    unsigned short payload[64] = {};
    snprintf(text, sizeof text, speed ? "{\"speedActual\":%d}" : "{\"RPMSpeed\":%d}", value);
    for (unsigned i = 0; text[i]; ++i) payload[i] = text[i];
    BasicString<unsigned short> str(payload);
    CdsDelegate handler = speed ? road : rpm;
    handler.function(handler.object, str);
}
}
#endif
