#pragma once

#if defined(_WIN32) || defined(__CYGWIN__)
#if defined(POLY_CORE_BUILDING_SHARED)
#define POLY_CORE_EXPORT __declspec(dllexport)
#elif defined(POLY_CORE_SHARED)
#define POLY_CORE_EXPORT __declspec(dllimport)
#else
#define POLY_CORE_EXPORT
#endif
#else
#define POLY_CORE_EXPORT __attribute__((visibility("default")))
#endif
