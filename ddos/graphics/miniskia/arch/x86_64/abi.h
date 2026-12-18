/* SPDX-License-Identifier: Apache-2.0 */
#ifndef __x86_64__
#error "MiniSkia x86_64 requires the 64-bit x86 ABI"
#endif
_Static_assert(sizeof(void *) == 8 && sizeof(long) == 8, "expected x86_64 LP64");
