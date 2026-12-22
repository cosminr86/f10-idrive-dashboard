// SPDX-License-Identifier: GPL-3.0-only
// delay a dispatch using elapsed time across wall-clock changes
#ifndef PLATFORM_IDRIVE_WAKEUP_HPP
#define PLATFORM_IDRIVE_WAKEUP_HPP
#include <errno.h>
#include <pthread.h>
#include <time.h>

namespace page_runtime {
class Wakeup {
public:
    typedef void (*Notify)(void*, unsigned);
    Wakeup(Notify notify, void* context)
        : notify_(notify), context_(context), token_(0), running_(false), armed_(false), closed_(false), fault_(false) {
        valid_ = pthread_mutex_init(&mutex_, 0) == 0;
    }

    bool arm(unsigned delay_ms, unsigned token) {
        if (!valid_) return false;
        pthread_mutex_lock(&mutex_);
        bool ok = !closed_ && !fault_ && clock_gettime(CLOCK_MONOTONIC, &due_) == 0;
        if (ok && !running_) ok = start();
        if (ok) {
            due_.tv_nsec += long(delay_ms % 1000) * 1000000;
            due_.tv_sec += delay_ms / 1000 + due_.tv_nsec / 1000000000;
            due_.tv_nsec %= 1000000000;
            token_ = token;
            armed_ = true;
            pthread_cond_signal(&changed_);
        }
        pthread_mutex_unlock(&mutex_);
        return ok;
    }

    void close() {
        if (!valid_) return;
        pthread_mutex_lock(&mutex_);
        const bool wait = running_ && !closed_;
        closed_ = true;
        if (wait) pthread_cond_signal(&changed_);
        pthread_mutex_unlock(&mutex_);
        if (wait) pthread_join(thread_, 0);
    }

private:
    bool start() {
        pthread_condattr_t attr;
        if (pthread_condattr_init(&attr)) return false;
        const bool ok = !pthread_condattr_setclock(&attr, CLOCK_MONOTONIC) && !pthread_cond_init(&changed_, &attr);
        pthread_condattr_destroy(&attr);
        if (!ok) return false;
        running_ = pthread_create(&thread_, 0, run, this) == 0;
        if (!running_) pthread_cond_destroy(&changed_);
        return running_;
    }

    static void* run(void* context) {
        static_cast<Wakeup*>(context)->loop();
        return 0;
    }

    void loop() {
        pthread_mutex_lock(&mutex_);
        while (!closed_ && !fault_) {
            const int result = armed_ ? pthread_cond_timedwait(&changed_, &mutex_, &due_) :
                                        pthread_cond_wait(&changed_, &mutex_);
            if (closed_) break;
            if (!result) continue;
            const bool notify = armed_;
            const unsigned token = token_;
            armed_ = false;
            if (result != ETIMEDOUT) fault_ = true;
            pthread_mutex_unlock(&mutex_);
            if (notify) notify_(context_, token);
            pthread_mutex_lock(&mutex_);
        }
        pthread_mutex_unlock(&mutex_);
    }

    Notify notify_;
    void* context_;
    pthread_mutex_t mutex_;
    pthread_cond_t changed_;
    pthread_t thread_;
    timespec due_;
    unsigned token_;
    bool valid_, running_, armed_, closed_, fault_;
};
}
#endif
