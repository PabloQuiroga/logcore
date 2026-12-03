#ifndef LOGCORE_EXPORT_H
#define LOGCORE_EXPORT_H

#if defined(_WIN32)
  #if defined(LOGCORE_BUILD_SHARED)
    #if defined(LOGCORE_EXPORTS)
      #define LOGCORE_API __declspec(dllexport)
    #else
      #define LOGCORE_API __declspec(dllimport)
    #endif
  #else
    #define LOGCORE_API
  #endif
#elif defined(__GNUC__) && __GNUC__ >= 4
  #define LOGCORE_API __attribute__((visibility("default")))
#else
  #define LOGCORE_API
#endif

#endif /* LOGCORE_EXPORT_H */
