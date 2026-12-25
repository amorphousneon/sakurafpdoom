//
// Copyright(C) 1993-1996 Id Software, Inc.
// Copyright(C) 2005-2014 Simon Howard
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// DESCRIPTION:
//	Fixed point implementation.
//



#include "stdlib.h"

#include "doomtype.h"
#include "i_system.h"

#include "m_fixed.h"




// Fixme. __USE_C_FIXED__ or something.

#ifndef USE_ASM
fixed_t
FixedMul
( fixed_t	a,
  fixed_t	b )
{
    return ((int64_t) a * (int64_t) b) >> FRACBITS;
}



//
// FixedDiv, C version.
//

#if EMBEDDED
fixed_t FixedDiv(fixed_t a, fixed_t b) {
	unsigned r0 = a, r1 = b;
	unsigned r12 = r0 ^ r1, r2, r3;
	r2 = r0 ^ ((int32_t)r0 >> 31);
	r3 = r1 ^ ((int32_t)r1 >> 31);
	r2 -= ((int32_t)r0 >> 31);
	r3 -= ((int32_t)r1 >> 31);
	r1 = r2 >> 15; r2 <<= 17;
	r0 = 0x7fffffff ^ ((int32_t)r12 >> 31);
	if (r1 >= r3) return r0;
	r0 = 2;
	for (;;) {
		int end = r0;
		r1 = r1 << 1 | r2 >> 31;
		r2 <<= 1;
		r0 += r0;
		if (r1 >= r3) r0++, r1 -= r3;
		if (end < 0) break;
	}
	if (r12 >> 31) r0 = -r0;
	return r0;
}
#else
fixed_t FixedDiv(fixed_t a, fixed_t b)
{
    if ((abs(a) >> 14) >= abs(b))
    {
	return (a^b) < 0 ? INT_MIN : INT_MAX;
    }
    else
    {
	int64_t result;

	result = ((int64_t) a << FRACBITS) / b;

	return (fixed_t) result;
    }
}
#endif
#endif

