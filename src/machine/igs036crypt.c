/***************************************************************************

  IGS036 encryption emulation

  From current MAME (igs036crypt.cpp, Andreas Naive, David Haywood): only
  the decryption, the game keys are sent by the internal ROM at run time.

  The encryption works on 16-bit words and consists of a rotation-based
  obfuscation, which depends on the word address only, layered upon an
  address-based XOR with a 256 bytes game key.

***************************************************************************/

#include "driver.h"
#include "igs036crypt.h"

#undef BIT
#define BIT(x,n) (((x) >> (n)) & 1)

/* the triggers describe under what conditions are every one of the 16 XORs activated */
static const UINT32 triggers[16][2] = {
	{0x000101, 0x000001}, {0x000802, 0x000800}, {0x000204, 0x000004}, {0x000408, 0x000408},
	{0x010010, 0x000010}, {0x020020, 0x000020}, {0x040040, 0x000040}, {0x080080, 0x080080},
	{0x100100, 0x000100}, {0x200200, 0x200000}, {0x400400, 0x400000}, {0x800801, 0x000001},
	{0x001004, 0x001000}, {0x002010, 0x002000}, {0x004040, 0x000040}, {0x008100, 0x008100}
};

/* The rotation depending on the 16 highest address bits depends on a series
   of functions on the 8 lowest word-address bits (bits 5 and 6 are unused) */
static int unknown(int address) { return 0; }
static int cZero  (int address) { return 0; }
static int cOne   (int address) { return 1; }
static int bit_3  (int address) { return BIT(address,3); }
static int bit_4  (int address) { return BIT(address,4); }
static int bit_7  (int address) { return BIT(address,7); }
static int not_3  (int address) { return BIT(address,3)^1; }
static int not_4  (int address) { return BIT(address,4)^1; }
static int not_7  (int address) { return BIT(address,7)^1; }
static int xor_37 (int address) { return BIT(address,3)^BIT(address,7); }
static int xnor_37(int address) { return BIT(address,3)^BIT(address,7)^1; }
static int xor_47 (int address) { return BIT(address,4)^BIT(address,7); }
static int xnor_47(int address) { return BIT(address,4)^BIT(address,7)^1; }
static int nor_34 (int address) { return (BIT(address,3)|BIT(address,4))^1; }
static int impl_43(int address) { return BIT(address,3)||(BIT(address,4)^1); }

static int (*const rot_enabling[16][4])(int) = {
	{bit_3  , not_3  , bit_3  , not_3  },
	{bit_3  , not_3  , bit_3  , not_3  },
	{bit_4  , bit_4  , bit_4  , bit_4  },
	{bit_4  , not_4  , bit_4  , not_4  },
	{bit_3  , bit_3  , bit_3  , bit_3  },
	{nor_34 , bit_7  , bit_7  , cZero  },
	{cZero  , cOne   , cZero  , cOne   },
	{impl_43, xor_37 , xnor_37, not_3  },
	{bit_3  , bit_3  , not_3  , not_3  },
	{bit_4  , bit_4  , not_4  , not_4  },
	{cZero  , cZero  , cZero  , cZero  },
	{nor_34 , bit_7  , not_7  , cOne   },
	{bit_3  , not_3  , bit_3  , not_3  },
	{cZero  , cOne   , cOne   , cZero  },
	{bit_4  , not_4  , bit_4  , not_4  },
	{unknown, unknown, unknown, unknown}
};

static int (*const rot_direction[4][8])(int) = {
	{bit_3  , xor_37 , xnor_37, not_3  , bit_3  , xor_37 , xnor_37, not_3  },
	{cZero  , not_7  , not_7  , cZero  , cZero  , not_7  , not_7  , cZero  },
	{bit_4  , xor_47 , xnor_47, not_4  , bit_4  , xor_47 , xnor_47, not_4  },
	{bit_3  , not_7  , bit_7  , cZero  , cOne   , not_7  , bit_7  , cZero  }
};

static int rot_enabled(int address, const int *group)
{
	int enabled = 0;
	int j;

	for (j = 0; j < 4; ++j)
	{
		if (BIT(address, 8 + group[j]))
		{
			int aux = address ^ (0x1b * BIT(address, 2));
			enabled = rot_enabling[group[j]][aux & 3](aux);
			break;
		}
	}
	return enabled;
}

static int rot_group(int address, const int *group)
{
	int aux = rot_direction[group[0] & 3][address & 7](address);
	return (aux * 2) - 1;
}

static int rotation(int address)
{
	static const int group15[] = {15,11, 7, 5};  /* 15 is a guess */
	static const int group14[] = {14, 9, 3, 2};
	static const int group13[] = {13,10, 6, 1};
	static const int group12[] = {12, 8, 4, 0};
	int enabled0, enabled1, enabled2, enabled3, rot, rot2;

	/* rotation depending on all the address bits */
	enabled0 = rot_enabled(address, group15);
	rot = enabled0 * rot_group(address, group15) * 9;

	enabled1 = enabled0 ^ rot_enabled(address, group14);
	rot += enabled1 * rot_group(address, group14) * 1;

	enabled2 = enabled0 ^ rot_enabled(address, group13);
	rot += enabled2 * rot_group(address, group13) * 2;

	enabled3 = enabled0 ^ rot_enabled(address, group12);
	rot += enabled3 * rot_group(address, group12) * 4;

	/* block-independent rotation (just depending on the lowest 8 bits) */
	rot2  = 4 * BIT(address,0);
	rot2 += 1 * BIT(address,4) * (BIT(address,0) * 2 - 1);
	rot2 += 4 * BIT(address,3) * (BIT(address,0) * 2 - 1);
	rot2 *= (BIT(address,7) | (BIT(address,0) ^ BIT(address,1) ^ 1)) * 2 - 1;
	rot2 += 2 * ((BIT(address,0) ^ BIT(address,1)) & (BIT(address,7) ^ 1));

	return (rot + rot2) & 0xf;
}

UINT16 igs036_decrypt(const UINT8 *key, UINT16 cipherword, int word_address)
{
	int i;
	int shift = rotation(word_address);
	int aux = ((cipherword << shift) | (cipherword >> (16 - shift))) & 0xffff;

	/* key-independent manipulation */
	aux = BITSWAP16(aux, 10,9,8,7,0,15,6,5, 14,13,4,3,12,11,2,1);

	/* key-dependent manipulation */
	for (i = 0; i < 16; ++i)
	{
		if ((word_address & triggers[i][0]) == triggers[i][1])
			aux ^= BIT(key[word_address & 0xff], i & 7) << i;
		else
			aux ^= BIT(0x1a3a, i) << i;
	}
	return aux;
}

/* decrypts a program held as 32-bit little endian words in host order:
   16-bit word n is half n & 1 of dword n >> 1; word_offset is the address
   of the first 16-bit word */
void igs036_decrypt_rom32(const UINT8 *key, data32_t *rom, int bytes, int word_offset)
{
	int i;

	for (i = 0; i < bytes / 4; i++)
	{
		UINT16 lo = igs036_decrypt(key, rom[i] & 0xffff, word_offset + i * 2);
		UINT16 hi = igs036_decrypt(key, rom[i] >> 16, word_offset + i * 2 + 1);
		rom[i] = lo | ((data32_t)hi << 16);
	}
}
