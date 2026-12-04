#ifndef LOGCORE_TEST_API_H
#define LOGCORE_TEST_API_H

/*
 * Internal test-only API visibility. Hook symbols are exported only when the
 * library is built with LOGCORE_BUILD_TESTS=ON, and are never installed as
 * part of the public headers.
 */
#if defined(LOGCORE_TEST_HOOKS_EXPORT)
  #include "logcore/export.h"
  #define LOGCORE_TEST_API LOGCORE_API
#else
  #define LOGCORE_TEST_API
#endif

#endif /* LOGCORE_TEST_API_H */
