/*****************************************************************//**
 * @file chu_io_rw.h
 *
 * @brief Define io rd/wr and address calculation macros
 * @author p chu
 * @version v1.0: initial release
 *********************************************************************/

#ifndef _CHU_IO_RW_H_INCLUDED
#define _CHU_IO_RW_H_INCLUDED

#include <inttypes.h>

/*********************************************************************
 * Generic low-level read and write access
 *  - offset: 32-bit word offset relative to base
 *  - 4*offset used for byte address
 *  - must bypass data cache for I/O access
 *  - may be replaced with vendor provided macros
 *    (if _VENDOR_IO_ACCESS_USED is defined)
 *********************************************************************/
#ifndef _VENDOR_IO_ACCESS_USED

#define io_read(base_addr, offset) \
    (*(volatile uint32_t *)((base_addr) + 4*(offset)))

#define io_write(base_addr, offset, data) \
    (*(volatile uint32_t *)((base_addr) + 4*(offset)) = (data))

#endif /* _VENDOR_IO_ACCESS_USED */

#endif /* _CHU_IO_RW_H_INCLUDED */
