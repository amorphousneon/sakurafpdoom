/*******************************************************************************
  Snes9x - Portable Super Nintendo Entertainment System (TM) emulator.
 
  (c) Copyright 1996 - 2002 Gary Henderson (gary.henderson@ntlworld.com) and
                            Jerremy Koot (jkoot@snes9x.com)

  (c) Copyright 2001 - 2004 John Weidman (jweidman@slip.net)

  (c) Copyright 2002 - 2004 Brad Jorsch (anomie@users.sourceforge.net),
                            funkyass (funkyass@spam.shaw.ca),
                            Joel Yliluoma (http://iki.fi/bisqwit/)
                            Kris Bleakley (codeviolation@hotmail.com),
                            Matthew Kendora,
                            Nach (n-a-c-h@users.sourceforge.net),
                            Peter Bortas (peter@bortas.org) and
                            zones (kasumitokoduck@yahoo.com)

  C4 x86 assembler and some C emulation code
  (c) Copyright 2000 - 2003 zsKnight (zsknight@zsnes.com),
                            _Demo_ (_demo_@zsnes.com), and Nach

  C4 C++ code
  (c) Copyright 2003 Brad Jorsch

  DSP-1 emulator code
  (c) Copyright 1998 - 2004 Ivar (ivar@snes9x.com), _Demo_, Gary Henderson,
                            John Weidman, neviksti (neviksti@hotmail.com),
                            Kris Bleakley, Andreas Naive

  DSP-2 emulator code
  (c) Copyright 2003 Kris Bleakley, John Weidman, neviksti, Matthew Kendora, and
                     Lord Nightmare (lord_nightmare@users.sourceforge.net

  OBC1 emulator code
  (c) Copyright 2001 - 2004 zsKnight, pagefault (pagefault@zsnes.com) and
                            Kris Bleakley
  Ported from x86 assembler to C by sanmaiwashi

  SPC7110 and RTC C++ emulator code
  (c) Copyright 2002 Matthew Kendora with research by
                     zsKnight, John Weidman, and Dark Force

  S-DD1 C emulator code
  (c) Copyright 2003 Brad Jorsch with research by
                     Andreas Naive and John Weidman
 
  S-RTC C emulator code
  (c) Copyright 2001 John Weidman
  
  ST010 C++ emulator code
  (c) Copyright 2003 Feather, Kris Bleakley, John Weidman and Matthew Kendora

  Super FX x86 assembler emulator code 
  (c) Copyright 1998 - 2003 zsKnight, _Demo_, and pagefault 

  Super FX C emulator code 
  (c) Copyright 1997 - 1999 Ivar, Gary Henderson and John Weidman


  SH assembler code partly based on x86 assembler code
  (c) Copyright 2002 - 2004 Marcus Comstedt (marcus@mc.pp.se) 

 
  Specific ports contains the works of other authors. See headers in
  individual files.
 
  Snes9x homepage: http://www.snes9x.com
 
  Permission to use, copy, modify and distribute Snes9x in both binary and
  source form, for non-commercial purposes, is hereby granted without fee,
  providing that this license information and copyright notice appear with
  all copies and any derived work.
 
  This software is provided 'as-is', without any express or implied
  warranty. In no event shall the authors be held liable for any damages
  arising from the use of this software.
 
  Snes9x is freeware for PERSONAL USE only. Commercial users should
  seek permission of the copyright holders first. Commercial use includes
  charging money for Snes9x or software derived from Snes9x.
 
  The copyright holders request that bug fixes and improvements to the code
  should be forwarded to them so everyone can benefit from the modifications
  in future versions.
 
  Super NES and Super Nintendo Entertainment System are trademarks of
  Nintendo Co., Limited and its subsidiary companies.
*******************************************************************************/

#ifndef _DSP1_H_
#define _DSP1_H_

extern void  (*SetDSP)(uint8, uint16);
extern uint8 (*GetDSP)(uint16);

void  DSP1SetByte(uint8 byte, uint16 address);
uint8 DSP1GetByte(uint16 address);

void  DSP2SetByte(uint8 byte, uint16 address);
uint8 DSP2GetByte(uint16 address);

void  DSP3SetByte(uint8 byte, uint16 address);
uint8 DSP3GetByte(uint16 address);
void  DSP3_Reset();

void  DSP4SetByte(uint8 byte, uint16 address);
uint8 DSP4GetByte(uint16 address);

struct SDSP1 {
	uint8 version;
    bool8 waiting4command;
    bool8 first_parameter;
    uint8 command;
    uint32 in_count;
    uint32 in_index;
    uint32 out_count;
    uint32 out_index;
    uint8 parameters [512];
    uint8 output [512];

#if DSP1_NEW
	int16 CentreX, CentreY, VOffset, VPlane_C, VPlane_E;
	// Azimuth and Zenith angles
	int16 SinAas, CosAas, SinAzs, CosAzs;
	// Clipped Zenith angle
	int16 SinAZS, CosAZS, SecAZS_C1, SecAZS_E1, SecAZS_C2, SecAZS_E2;
	int16 Nx, Ny, Nz, Gx, Gy, Gz, C_Les, E_Les, G_Les;
	int16 matrixA[3][3], matrixB[3][3], matrixC[3][3];
	int16 Op00Multiplicand, Op00Multiplier, Op00Result;
	int16 Op20Multiplicand, Op20Multiplier, Op20Result;
	int16 Op10Coefficient, Op10Exponent;
	int16 Op10CoefficientR, Op10ExponentR;
	int16 Op04Angle, Op04Radius, Op04Sin, Op04Cos;
	int16 Op0CA, Op0CX1, Op0CY1, Op0CX2, Op0CY2;
	int16 Op02FX, Op02FY, Op02FZ;
	int16 Op02LFE, Op02LES, Op02AAS, Op02AZS;
	int16 Op02VOF, Op02VVA, Op02CX, Op02CY;
	int16 Op0AVS, Op0AA, Op0AB, Op0AC, Op0AD;
	int16 Op06X, Op06Y, Op06Z, Op06H, Op06V, Op06M;
	int16 Op01m, Op01Zr, Op01Xr, Op01Yr;
	int16 Op11m, Op11Zr, Op11Xr, Op11Yr;
	int16 Op21m, Op21Zr, Op21Xr, Op21Yr;
	int16 Op0DX, Op0DY, Op0DZ, Op0DF, Op0DL, Op0DU;
	int16 Op1DX, Op1DY, Op1DZ, Op1DF, Op1DL, Op1DU;
	int16 Op2DX, Op2DY, Op2DZ, Op2DF, Op2DL, Op2DU;
	int16 Op03F, Op03L, Op03U, Op03X, Op03Y, Op03Z;
	int16 Op13F, Op13L, Op13U, Op13X, Op13Y, Op13Z;
	int16 Op23F, Op23L, Op23U, Op23X, Op23Y, Op23Z;
	int16 Op14Zr, Op14Xr, Op14Yr, Op14U;
	int16 Op14F, Op14L, Op14Zrr, Op14Xrr, Op14Yrr;
	int16 Op0EH, Op0EV, Op0EX, Op0EY;
	int16 Op0BX, Op0BY, Op0BZ, Op0BS;
	int16 Op1BX, Op1BY, Op1BZ, Op1BS;
	int16 Op2BX, Op2BY, Op2BZ, Op2BS;
	int16 Op28X, Op28Y, Op28Z, Op28R;
	int16 Op1CX, Op1CY, Op1CZ;
	int16 Op1CXBR, Op1CYBR, Op1CZBR;
	int16 Op1CXAR, Op1CYAR, Op1CZAR;
	int16 Op1CX1, Op1CY1, Op1CZ1;
	int16 Op1CX2, Op1CY2, Op1CZ2;
	uint16 Op0FRamsize, Op0FPass;
	int16 Op2FUnknown, Op2FSize;
	int16 Op08X, Op08Y, Op08Z, Op08Ll, Op08Lh;
	int16 Op18X, Op18Y, Op18Z, Op18R, Op18D;
	int16 Op38X, Op38Y, Op38Z, Op38R, Op38D;
#endif
};
extern struct SDSP0 { uint32 boundary; } DSP0;

START_EXTERN_C
void S9xResetDSP1 ();
uint8 S9xGetDSP (uint16 Address);
void S9xSetDSP (uint8 Byte, uint16 Address);

extern struct SDSP1 DSP1;
END_EXTERN_C

#endif
