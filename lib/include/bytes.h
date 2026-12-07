#ifndef LOS_LIB_BYTES_H
#define LOS_LIB_BYTES_H

#include <stddef.h>
#if !defined(LOS_ENDIAN_LITTLE) && !defined(LOS_ENDIAN_BIG)
        #error "No endianness defined"
#endif

#include <_helper.h>
#include <stdint.h>

inline static uint32_t bswap_32(uint32_t x)
{
        return ((x & 0x000000FF) << 24) | ((x & 0x0000FF00) << 8) |
               ((x & 0x00FF0000) >> 8) | ((x & 0xFF000000) >> 24);
}

inline static uint16_t bswap_16(uint16_t x)
{
        return ((x & 0x00FF) << 8) | ((x & 0xFF00) >> 8);
}

inline static uint32_t read_big_endian_32(uint32_t x)
{
        if (__is_defined(LOS_ENDIAN_LITTLE))
                return bswap_32(x);
        if (__is_defined(LOS_ENDIAN_BIG))
                return x;
}

inline static uint32_t read_little_endian_32(uint32_t x)
{
        if (__is_defined(LOS_ENDIAN_LITTLE))
                return x;
        if (__is_defined(LOS_ENDIAN_BIG))
                return bswap_32(x);
}

inline static uint16_t read_big_endian_16(uint16_t x)
{
        if (__is_defined(LOS_ENDIAN_LITTLE))
                return bswap_16(x);
        if (__is_defined(LOS_ENDIAN_BIG))
                return x;
}

inline static uint16_t read_little_endian_16(uint16_t x)
{
        if (__is_defined(LOS_ENDIAN_LITTLE))
                return x;
        if (__is_defined(LOS_ENDIAN_BIG))
                return bswap_16(x);
}

#endif
