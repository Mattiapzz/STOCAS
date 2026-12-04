#pragma once

#if defined(_WIN32) || defined(__CYGWIN__)
#if defined(ATOM_CORE_BUILDING_SHARED)
#define ATOM_CORE_EXPORT __declspec(dllexport)
#elif defined(ATOM_CORE_SHARED)
#define ATOM_CORE_EXPORT __declspec(dllimport)
#else
#define ATOM_CORE_EXPORT
#endif
#else
#define ATOM_CORE_EXPORT __attribute__((visibility("default")))
#endif
