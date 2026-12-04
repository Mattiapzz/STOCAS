#pragma once

#if defined(_WIN32) || defined(__CYGWIN__)
#if defined(CALCULUS_CORE_BUILDING_SHARED)
#define CALCULUS_CORE_EXPORT __declspec(dllexport)
#elif defined(CALCULUS_CORE_SHARED)
#define CALCULUS_CORE_EXPORT __declspec(dllimport)
#else
#define CALCULUS_CORE_EXPORT
#endif
#else
#define CALCULUS_CORE_EXPORT __attribute__((visibility("default")))
#endif
