#pragma once
#include <mutex>
#include <pthread.h>
#include <stdlib.h>
class CeLock {
    pthread_mutex_t handle = PTHREAD_RECURSIVE_MUTEX_INITIALIZER_NP;
public:
    CeLock() = default;
    CeLock(const CeLock&) = delete;
    CeLock& operator=(const CeLock&) = delete;
    ~CeLock(){ pthread_mutex_destroy(&handle); }
    void lock(){ if(pthread_mutex_lock(&handle)) abort(); }
    void unlock(){ if(pthread_mutex_unlock(&handle)) abort(); }
};
