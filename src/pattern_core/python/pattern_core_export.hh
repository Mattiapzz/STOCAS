#pragma once

#if defined(_WIN32) || defined(__CYGWIN__)
#if defined(PATTERN_CORE_BUILDING_SHARED)
#define PATTERN_CORE_EXPORT __declspec(dllexport)
#elif defined(PATTERN_CORE_SHARED)
#define PATTERN_CORE_EXPORT __declspec(dllimport)
#else
#define PATTERN_CORE_EXPORT
#endif
#else
#define PATTERN_CORE_EXPORT __attribute__((visibility("default")))
#endif
