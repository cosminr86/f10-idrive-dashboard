// SPDX-License-Identifier: GPL-3.0-only
// the iDrive calls of the first start notice, recorded for its host test
#ifndef PLATFORM_IDRIVE_TEST_NOTICE_HMI_HPP
#define PLATFORM_IDRIVE_TEST_NOTICE_HMI_HPP
#include "platform/idrive/notice.hpp"
#include <assert.h>

namespace bmw {
class IDispatcher {};
class Bundle {};
// the page's own thread is this test's main thread
static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
static Runnable* queued;
static FocusHandler focus, ok;
static unsigned opened, closed, writes;
static char texts[20][80];

template<class T> BasicString<T>::BasicString(const T* text) : characters_(const_cast<T*>(text)) {}
template<class T> BasicString<T>::~BasicString() {}
Parcel::Parcel() : storage_() {}
Parcel::Parcel(bool value) : storage_() { storage_[0] = value; }
bool Parcel::readBool(bool& state) const { state = storage_[0] != 0; return true; }
PluginApp::PluginApp(IDispatcher&, BasicString<char>, const Bundle&, const Bundle&) {}
PluginApp::~PluginApp() {}
void PluginApp::addHandler(unsigned state, unsigned event, const FocusHandler& handler) {
    assert(state == 11 && event == 1);
    focus = handler;
}
void PluginApp::addHandler(unsigned action, const FocusHandler& handler) {
    assert(action == 13);
    ok = handler;
}
void PluginApp::post(Runnable* task, unsigned delay_ms) {
    assert(!delay_ms);
    pthread_mutex_lock(&mutex);
    queued = task;
    pthread_mutex_unlock(&mutex);
}
bool PluginApp::updateModel(unsigned model, const char* text) {
    assert(model < 20);
    snprintf(texts[model], sizeof texts[model], "%s", text);
    ++writes;
    return true;
}
void PluginApp::triggerEvent(unsigned event) {
    assert(event == 12);
    ++opened;
}
void PluginApp::triggerEvent(unsigned event, const Parcel& argument) {
    bool open = true;
    assert(event == 12 && argument.readBool(open) && !open);
    ++closed;
    focus.function(focus.object, Parcel(false));
}
static void runFor(unsigned ms) {
    const uint64_t end = page_runtime::now_ms() + ms;
    while (page_runtime::now_ms() < end) {
        pthread_mutex_lock(&mutex);
        Runnable* task = queued;
        queued = 0;
        pthread_mutex_unlock(&mutex);
        if (task) task->run();
        usleep(5000);
    }
}
}
#endif
