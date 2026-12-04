#pragma once

#if defined(_WIN32) || defined(__CYGWIN__)
#if defined(TENSOR_CORE_BUILDING_SHARED)
#define TENSOR_CORE_EXPORT __declspec(dllexport)
#elif defined(TENSOR_CORE_SHARED)
#define TENSOR_CORE_EXPORT __declspec(dllimport)
#else
#define TENSOR_CORE_EXPORT
#endif
#else
#define TENSOR_CORE_EXPORT __attribute__((visibility("default")))
#endif
