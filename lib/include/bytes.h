#ifndef LOS_LIB_BYTES_H
#define LOS_LIB_BYTES_H

#include <stddef.h>
#if !defined(LOS_ENDIAN_LITTLE) && !defined(LOS_ENDIAN_BIG)
        #error "No endianness defined"
#endif

#include <_helper.h>
#include <stdint.h>

#define los_bytes_convert_func(n)                                              \
        inline static uint##n##_t convert_if_not_be_##n(uint##n##_t x)         \
        {                                                                      \
                if (__is_defined(LOS_ENDIAN_LITTLE))                           \
                        return bswap_##n(x);                                   \
                if (__is_defined(LOS_ENDIAN_BIG))                              \
                        return x;                                              \
        }                                                                      \
        inline static uint##n##_t host_to_be_##n(uint##n##_t x)                \
        {                                                                      \
                return convert_if_not_be_##n(x);                               \
        }                                                                      \
                                                                               \
        inline static uint##n##_t be_to_host_##n(uint##n##_t x)                \
        {                                                                      \
                return convert_if_not_be_##n(x);                               \
        }                                                                      \
        inline static uint##n##_t convert_if_not_le_##n(uint##n##_t x)         \
        {                                                                      \
                if (__is_defined(LOS_ENDIAN_LITTLE))                           \
                        return x;                                              \
                if (__is_defined(LOS_ENDIAN_BIG))                              \
                        return bswap_##n(x);                                   \
        }                                                                      \
        inline static uint##n##_t host_to_le_##n(uint##n##_t x)                \
        {                                                                      \
                return convert_if_not_le_##n(x);                               \
        }                                                                      \
                                                                               \
        inline static uint##n##_t le_to_host_##n(uint##n##_t x)                \
        {                                                                      \
                return convert_if_not_le_##n(x);                               \
        }

inline static uint32_t bswap_32(uint32_t x)
{
        return ((x & 0x000000FF) << 24) | ((x & 0x0000FF00) << 8) |
               ((x & 0x00FF0000) >> 8) | ((x & 0xFF000000) >> 24);
}

inline static uint16_t bswap_16(uint16_t x)
{
        return ((x & 0x00FF) << 8) | ((x & 0xFF00) >> 8);
}

los_bytes_convert_func(32);
los_bytes_convert_func(16);

#endif
