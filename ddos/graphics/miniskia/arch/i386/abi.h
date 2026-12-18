/* SPDX-License-Identifier: Apache-2.0 */
#ifndef __i386__
#error "MiniSkia i386 requires the 32-bit x86 ABI"
#endif
#ifdef __SSE2__
#error "Baseline EDOS code must not require SSE2"
#endif
_Static_assert(sizeof(void *) == 4 && sizeof(long) == 4, "expected i386 ILP32");
