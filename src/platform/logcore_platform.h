#ifndef LOGCORE_PLATFORM_H
#define LOGCORE_PLATFORM_H

#include "logcore/logger.h"

#if defined(_WIN32)
  #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
  #endif
  #include <windows.h>
  typedef SRWLOCK logcore_platform_mutex_t;
#else
  #include <pthread.h>
  typedef pthread_mutex_t logcore_platform_mutex_t;
#endif

LogStatus logcore_platform_mutex_init(logcore_platform_mutex_t *mutex);
LogStatus logcore_platform_mutex_trylock(logcore_platform_mutex_t *mutex);
LogStatus logcore_platform_mutex_lock(logcore_platform_mutex_t *mutex);
LogStatus logcore_platform_mutex_unlock(logcore_platform_mutex_t *mutex);
LogStatus logcore_platform_mutex_destroy(logcore_platform_mutex_t *mutex);

#endif /* LOGCORE_PLATFORM_H */
