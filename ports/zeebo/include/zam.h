/* Zeebo's zam.h. It shadows sdk/include/zam.h (ports/zeebo/include comes first on the include
 * path), which insists on SH4ZAM's SH-4 back end. Here SH4ZAM runs its portable software back
 * end, selected by its own headers off the SH-4, and the helpers keep the names the tree uses. */
#ifndef ZAM_H
#define ZAM_H
#include <sg_xpt.h>
#include <sh4zam/shz_cdefs.h>

#define ZAM_INLINE static inline __attribute__((always_inline))
#define ZAM_INLINE_FLAT static inline __attribute__((always_inline, flatten))

/* the tree's headers name the SH-4 back end's two entries directly; the software back end
 * serves the same calls under the generic names */
#define shz_sincosu16_sh4 shz_sincosu16
#define shz_inv_sqrtf_fsrra_sh4 shz_inv_sqrtf

/* the Dreamcast keeps this test for uncached areas, where a copy may store only its own
 * width. the Zeebo's RAM is one flat area, so every address passes */
#define ZAM_SYSTEM_RAM_BITS 0U
#define ZAM_SYSTEM_RAM 0U
ZAM_INLINE Bool zam_in_system_ram(uintptr_t address)
{
    (void)address;
    return 1;
}

/* fails the compile unless zam_##name's type is compatible with name's */
#define ZAM_ASSERT_COMPATIBLE(name)                                            \
    _Static_assert(__builtin_types_compatible_p(__typeof__(name),              \
                                                __typeof__(zam_##name)),       \
                   "zam_" #name " doesn't take and return what " #name " does")
#endif
