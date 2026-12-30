/***************************************************************************

    Jackie Chan - The Kung-Fu Master
    Jackie Chan in Fists of Fire

    (c) Kaneko 1995

    Driver from MAME 0.264 (kaneko/jchan.cpp, by David Haywood, Sebastien
    Volpe, Luca Elia and others).

    Hardware:
    - 2 x TMP68HC000N-16
    - Kaneko VIEW2-CHIP tilemaps (two 16x16 layers with line scroll)
    - 2 x Super Kaneko Nova sprite chips (the SKNS sprite code of
      suprnova_vidhrdw.c): one on each CPU, the second for the background
    - Kaneko TBSOP01 "ToyBox" MCU (NEC uPD78324) with a 93C46 EEPROM,
      simulated (machine/kaneko_toybox.c)
    - YMZ280B

    The interrupt generation is not understood (as in MAME): the order
    below must be kept, or jchan2 crashes when certain characters win or
    lose without a finish move.

***************************************************************************/

#include "driver.h"
#include "state.h"
#include "machine/kaneko_toybox.h"
#include "sound/ymz280b.h"

/* suprnova_vidhrdw.c */
void skns_sprite_kludge(int x, int y);
void skns_drawsprites_ex( struct mame_bitmap *bitmap, const struct rectangle *cliprect, data32_t *spriteram_source, int spriteram_bytes, data32_t *spc_regs, int region, int pri_bits );

static data16_t jchan_mainsub_shared_ram[0x4000/2];
static data16_t *jchan_spriteram[2];
static size_t    jchan_spriteram_size[2];
static data16_t *jchan_sprregs[2];
static data32_t *jchan_sprite_ram32[2];
static data32_t  jchan_sprite_regs32[2][0x40/4];
static data16_t *jchan_view2_vram[2];
static data16_t *jchan_view2_scroll[2];
static data16_t  jchan_view2_regs[0x20/2];
static data16_t  jchan_ctrl[4];
static int       jchan_irq_sub_enable;

static struct tilemap *jchan_tmap[2];
static struct mame_bitmap *jchan_sprite_bitmap[2];
static UINT8 jchan_pri_lookup[256];


/***************************************************************************

    VIEW2 tilemaps (kaneko_tmap.cpp)

***************************************************************************/

#define VIEW2_DX	33
#define VIEW2_DY	11

INLINE void jchan_get_tile_info(int layer, int tile_index)
{
	data16_t attr = jchan_view2_vram[layer][2 * tile_index + 0];
	data16_t code = jchan_view2_vram[layer][2 * tile_index + 1];

	SET_TILE_INFO(0, code, (attr >> 2) & 0x3f, TILE_FLIPXY(attr & 3));
	tile_info.priority = (attr >> 8) & 7;
}

static void get_tile_info_0(int tile_index) { jchan_get_tile_info(0, tile_index); }
static void get_tile_info_1(int tile_index) { jchan_get_tile_info(1, tile_index); }

/* VIEW2 map: $0000 layer 1, $1000 layer 0, $2000 line scroll 1, $3000 line scroll 0 */
static WRITE16_HANDLER( jchan_view2_w )
{
	int layer = (offset & 0x0800) ? 0 : 1;
	int index = offset & 0x07ff;

	if (offset & 0x1000)
		COMBINE_DATA(&jchan_view2_scroll[layer][index]);
	else
	{
		data16_t old = jchan_view2_vram[layer][index];
		COMBINE_DATA(&jchan_view2_vram[layer][index]);
		if (old != jchan_view2_vram[layer][index])
			tilemap_mark_tile_dirty(jchan_tmap[layer], index / 2);
	}
}

static READ16_HANDLER( jchan_view2_r )
{
	int layer = (offset & 0x0800) ? 0 : 1;
	int index = offset & 0x07ff;

	return (offset & 0x1000) ? jchan_view2_scroll[layer][index] : jchan_view2_vram[layer][index];
}

static READ16_HANDLER( jchan_view2_regs_r )
{
	return jchan_view2_regs[offset];
}

static WRITE16_HANDLER( jchan_view2_regs_w )
{
	COMBINE_DATA(&jchan_view2_regs[offset]);
}

static void jchan_view2_prepare(void)
{
	data16_t layers_flip_0 = jchan_view2_regs[4];
	data16_t layer0_scrollx = jchan_view2_regs[2];
	data16_t layer0_scrolly = jchan_view2_regs[3] >> 6;
	data16_t layer1_scrollx = jchan_view2_regs[0];
	data16_t layer1_scrolly = jchan_view2_regs[1] >> 6;
	int i;

	tilemap_set_enable(jchan_tmap[0], ~layers_flip_0 & 0x1000);
	tilemap_set_enable(jchan_tmap[1], ~layers_flip_0 & 0x0010);

	tilemap_set_flip(jchan_tmap[0], ((layers_flip_0 & 0x0100) ? TILEMAP_FLIPY : 0) | ((layers_flip_0 & 0x0200) ? TILEMAP_FLIPX : 0));
	tilemap_set_flip(jchan_tmap[1], ((layers_flip_0 & 0x0100) ? TILEMAP_FLIPY : 0) | ((layers_flip_0 & 0x0200) ? TILEMAP_FLIPX : 0));

	tilemap_set_scrolly(jchan_tmap[0], 0, layer0_scrolly);
	tilemap_set_scrolly(jchan_tmap[1], 0, layer1_scrolly);

	for (i = 0; i < 0x200; i++)
	{
		data16_t scroll;
		scroll = (layers_flip_0 & 0x0800) ? jchan_view2_scroll[0][i] : 0;
		tilemap_set_scrollx(jchan_tmap[0], i, (data16_t)(layer0_scrollx + scroll) >> 6);
		scroll = (layers_flip_0 & 0x0008) ? jchan_view2_scroll[1][i] : 0;
		tilemap_set_scrollx(jchan_tmap[1], i, (data16_t)(layer1_scrollx + scroll) >> 6);
	}
}


/***************************************************************************

    Video

***************************************************************************/

static void jchan_postload(void)
{
	tilemap_mark_all_tiles_dirty(jchan_tmap[0]);
	tilemap_mark_all_tiles_dirty(jchan_tmap[1]);
}

VIDEO_START( jchan )
{
	int i, b;
	int xdim = Machine->drv->screen_width;
	int ydim = Machine->drv->screen_height;

	for (i = 0; i < 2; i++)
	{
		jchan_sprite_ram32[i] = auto_malloc(0x4000);
		jchan_sprite_bitmap[i] = auto_bitmap_alloc_depth(xdim, ydim, 16);
		if (!jchan_sprite_ram32[i] || !jchan_sprite_bitmap[i])
			return 1;
		memset(jchan_sprite_ram32[i], 0, 0x4000);
		memset(jchan_sprite_regs32[i], 0, sizeof(jchan_sprite_regs32[i]));
	}

	jchan_view2_vram[0]   = auto_malloc(0x1000);
	jchan_view2_vram[1]   = auto_malloc(0x1000);
	jchan_view2_scroll[0] = auto_malloc(0x1000);
	jchan_view2_scroll[1] = auto_malloc(0x1000);
	if (!jchan_view2_vram[0] || !jchan_view2_vram[1] || !jchan_view2_scroll[0] || !jchan_view2_scroll[1])
		return 1;
	memset(jchan_view2_vram[0], 0, 0x1000);
	memset(jchan_view2_vram[1], 0, 0x1000);
	memset(jchan_view2_scroll[0], 0, 0x1000);
	memset(jchan_view2_scroll[1], 0, 0x1000);
	memset(jchan_view2_regs, 0, sizeof(jchan_view2_regs));

	jchan_tmap[0] = tilemap_create(get_tile_info_0, tilemap_scan_rows, TILEMAP_TRANSPARENT, 16, 16, 0x20, 0x20);
	jchan_tmap[1] = tilemap_create(get_tile_info_1, tilemap_scan_rows, TILEMAP_TRANSPARENT, 16, 16, 0x20, 0x20);
	if (!jchan_tmap[0] || !jchan_tmap[1])
		return 1;

	for (i = 0; i < 2; i++)
	{
		tilemap_set_transparent_pen(jchan_tmap[i], 0);
		tilemap_set_scroll_rows(jchan_tmap[i], 0x200);	/* Line Scroll */
		tilemap_set_scrolldy(jchan_tmap[i], -VIEW2_DY, ydim + VIEW2_DY - 1);
	}
	tilemap_set_scrolldx(jchan_tmap[0], -VIEW2_DX,       xdim + VIEW2_DX - 1);
	tilemap_set_scrolldx(jchan_tmap[1], -(VIEW2_DX + 2), xdim + (VIEW2_DX + 2) - 1);

	/* the tilemaps are drawn with one priority bit per category (the priority bitmap is ORed):
	   the highest bit is the category drawn last, as in MAME */
	for (i = 0; i < 256; i++)
	{
		jchan_pri_lookup[i] = 0;
		for (b = 7; b >= 0; b--)
			if (i & (1 << b)) { jchan_pri_lookup[i] = b; break; }
	}

	state_save_register_UINT32("jchan", 0, "sprite_ram32_0", jchan_sprite_ram32[0], 0x4000/4);
	state_save_register_UINT32("jchan", 0, "sprite_ram32_1", jchan_sprite_ram32[1], 0x4000/4);
	state_save_register_UINT32("jchan", 0, "sprite_regs32_0", jchan_sprite_regs32[0], 0x40/4);
	state_save_register_UINT32("jchan", 0, "sprite_regs32_1", jchan_sprite_regs32[1], 0x40/4);
	state_save_register_UINT16("jchan", 0, "view2_vram_0", jchan_view2_vram[0], 0x1000/2);
	state_save_register_UINT16("jchan", 0, "view2_vram_1", jchan_view2_vram[1], 0x1000/2);
	state_save_register_UINT16("jchan", 0, "view2_scroll_0", jchan_view2_scroll[0], 0x1000/2);
	state_save_register_UINT16("jchan", 0, "view2_scroll_1", jchan_view2_scroll[1], 0x1000/2);
	state_save_register_UINT16("jchan", 0, "view2_regs", jchan_view2_regs, 0x20/2);
	state_save_register_func_postload(jchan_postload);

	return 0;
}

VIDEO_UPDATE( jchan )
{
	int chip, i, x, y;

	fillbitmap(bitmap, Machine->pens[0x7f00], cliprect);	/* verified */
	fillbitmap(priority_bitmap, 0, cliprect);

	jchan_view2_prepare();

	for (i = 0; i < 8; i++)
	{
		tilemap_draw(bitmap, cliprect, jchan_tmap[0], i, 1 << i);
		tilemap_draw(bitmap, cliprect, jchan_tmap[1], i, 1 << i);
	}

	for (chip = 0; chip < 2; chip++)
	{
		fillbitmap(jchan_sprite_bitmap[chip], 0, cliprect);
		skns_drawsprites_ex(jchan_sprite_bitmap[chip], cliprect, jchan_sprite_ram32[chip], 0x4000, jchan_sprite_regs32[chip], chip ? REGION_GFX2 : REGION_GFX1, 1);
	}

	/* TODO (as in MAME): verify the sprite-tile priorities from real hardware */
	for (y = cliprect->min_y; y <= cliprect->max_y; y++)
	{
		const UINT16 *src1 = (UINT16 *)jchan_sprite_bitmap[0]->line[y];
		const UINT16 *src2 = (UINT16 *)jchan_sprite_bitmap[1]->line[y];
		UINT8 *tilepri = (UINT8 *)priority_bitmap->line[y];
		UINT16 *dst = (UINT16 *)bitmap->line[y];

		for (x = cliprect->min_x; x <= cliprect->max_x; x++)
		{
			UINT16 pixdata1 = src1[x];
			UINT16 pixdata2 = src2[x];
			UINT16 pridata1 = (pixdata1 >> 14) & 3;
			UINT16 pridata2 = (pixdata2 >> 14) & 3;
			UINT8 bgpridata = jchan_pri_lookup[tilepri[x]] >> 1;
			int pen = -1;

			if (pridata1 >= bgpridata)
			{
				if (pridata2 >= bgpridata)
				{
					if (pridata2 >= pridata1)
					{
						if (pixdata2 & 0xff)		pen = pixdata2;
						else if (pixdata1 & 0xff)	pen = pixdata1;
					}
					else
					{
						if (pixdata1 & 0xff)		pen = pixdata1;
						else if (pixdata2 & 0xff)	pen = pixdata2;
					}
				}
				else
				{
					if (pixdata1 & 0xff)			pen = pixdata1;
				}
			}
			else if (pridata2 >= bgpridata)
			{
				if (pixdata2 & 0xff)				pen = pixdata2;
			}

			if (pen >= 0)
			{
				dst[x] = Machine->pens[(pen & 0x3fff) | 0x4000];
			}
		}
	}
}


/***************************************************************************

    Interrupts, controls, main <-> sub communication

***************************************************************************/

static void jchan_scanline(int scanline)
{
	int next;

	if (scanline == 240)
	{
		int chip, i;
		for (chip = 0; chip < 2; chip++)	/* sprites are 1 frame delayed */
			for (i = 0; i < jchan_spriteram_size[chip] / 4; i++)
				jchan_sprite_ram32[chip][i] = (jchan_spriteram[chip][i * 2 + 1] << 16) | jchan_spriteram[chip][i * 2];
		cpunum_set_input_line(0, 1, HOLD_LINE);
	}

	if (scanline == 11)
		cpunum_set_input_line(0, 2, HOLD_LINE);

	if (jchan_irq_sub_enable)
	{
		if (scanline == 240)
			cpunum_set_input_line(1, 1, HOLD_LINE);

		if (scanline == 249)
			cpunum_set_input_line(1, 2, HOLD_LINE);

		if (scanline == 11)
			cpunum_set_input_line(1, 3, HOLD_LINE);
	}

	if (scanline < 11)			next = 11;
	else if (scanline < 240)	next = 240;
	else if (scanline < 249)	next = 249;
	else						next = 11;
	timer_set(cpu_getscanlinetime(next), next, jchan_scanline);
}

static MACHINE_INIT( jchan )
{
	jchan_irq_sub_enable = 0;
	memset(jchan_mainsub_shared_ram, 0, sizeof(jchan_mainsub_shared_ram));
	kaneko_toybox_reset();
	timer_set(cpu_getscanlinetime(11), 11, jchan_scanline);
}

static WRITE16_HANDLER( jchan_ctrl_w )
{
	COMBINE_DATA(&jchan_ctrl[offset]);
	jchan_irq_sub_enable = jchan_ctrl[0] & 0x8000;	/* hack / guess! */
}

/*
    Controls handling routine is $21e2a, part of IT 1.
    The "Buttons Layout" DIP switch selects where buttons 3 and 4 are read:
    3+1: P1/P2 button 3 in $f00000/2 bit 14, button 4 in $f00006 bits 8 and 10
    2+2: buttons 3 and 4 of P1/P2 in $f00006 bits 8-11
*/
static READ16_HANDLER( jchan_ctrl_r )
{
	int layout_3_1 = readinputport(5) & 0x8000;
	int p1 = readinputport(0);
	int p2 = readinputport(1);
	int extra = readinputport(3);
	int buttons = readinputport(4);	/* buttons 3 and 4 of both players, active low */

	if (layout_3_1)
	{
		p1 = (p1 & ~0x4000) | ((buttons & 0x01) ? 0x4000 : 0);
		p2 = (p2 & ~0x4000) | ((buttons & 0x04) ? 0x4000 : 0);
		extra = (extra & ~0x0f00) | 0x0a00 | ((buttons & 0x02) ? 0x0100 : 0) | ((buttons & 0x08) ? 0x0400 : 0);
	}
	else
	{
		p1 |= 0x4000;
		p2 |= 0x4000;
		extra = (extra & ~0x0f00) | ((buttons & 0x0f) << 8);
	}

	switch (offset)
	{
		case 0: return p1;
		case 1: return p2;
		case 2: return readinputport(2);
		case 3: return extra;
	}
	return jchan_ctrl[offset & 3];
}

/* communications - hacky! */
static READ16_HANDLER( jchan_shared_r )
{
	return jchan_mainsub_shared_ram[offset];
}

static WRITE16_HANDLER( jchan_main_shared_w )
{
	COMBINE_DATA(&jchan_mainsub_shared_ram[offset]);
	if (offset == 0x03ffe/2)	/* main2sub command */
		cpunum_set_input_line(1, 4, HOLD_LINE);
}

static WRITE16_HANDLER( jchan_sub_shared_w )
{
	COMBINE_DATA(&jchan_mainsub_shared_ram[offset]);
	if (offset == 0x0000/2)		/* sub2main command */
		cpunum_set_input_line(0, 3, HOLD_LINE);
}

/* ram convert for suprnova (requires 32-bit stuff) */
static void jchan_spriteregs_w(int chip, offs_t offset, data16_t data, data16_t mem_mask)
{
	COMBINE_DATA(&jchan_sprregs[chip][offset]);
	offset >>= 1;
	jchan_sprite_regs32[chip][offset] = (jchan_sprregs[chip][offset * 2 + 1] << 16) | jchan_sprregs[chip][offset * 2];
}

static WRITE16_HANDLER( jchan_spriteregs_0_w ) { jchan_spriteregs_w(0, offset, data, mem_mask); }
static WRITE16_HANDLER( jchan_spriteregs_1_w ) { jchan_spriteregs_w(1, offset, data, mem_mask); }


/***************************************************************************

    Memory maps

***************************************************************************/

static ADDRESS_MAP_START( jchan_main, ADDRESS_SPACE_PROGRAM, 16 )
	AM_RANGE(0x000000, 0x1fffff) AM_ROM
	AM_RANGE(0x200000, 0x20ffff) AM_RAM	/* Work RAM */
	AM_RANGE(0x300000, 0x30ffff) AM_RAM AM_BASE(&kaneko_toybox_mcuram)	/* MCU share */
	AM_RANGE(0x330000, 0x330001) AM_WRITE(kaneko_toybox_mcu_com0_w)
	AM_RANGE(0x340000, 0x340001) AM_WRITE(kaneko_toybox_mcu_com1_w)
	AM_RANGE(0x350000, 0x350001) AM_WRITE(kaneko_toybox_mcu_com2_w)
	AM_RANGE(0x360000, 0x360001) AM_WRITE(kaneko_toybox_mcu_com3_w)
	AM_RANGE(0x370000, 0x370001) AM_READ(kaneko_toybox_mcu_status_r)
	AM_RANGE(0x400000, 0x403fff) AM_READWRITE(jchan_shared_r, jchan_main_shared_w)	/* shared with the sub CPU */
	AM_RANGE(0x500000, 0x503fff) AM_RAM AM_BASE(&jchan_spriteram[0]) AM_SIZE(&jchan_spriteram_size[0])	/* 1st sprite layer */
	AM_RANGE(0x600000, 0x60003f) AM_READWRITE(MRA16_RAM, jchan_spriteregs_0_w) AM_BASE(&jchan_sprregs[0])
	AM_RANGE(0x700000, 0x70ffff) AM_READWRITE(MRA16_RAM, paletteram16_xGGGGGRRRRRBBBBB_word_w) AM_BASE(&paletteram16)
	AM_RANGE(0xf00000, 0xf00007) AM_READWRITE(jchan_ctrl_r, jchan_ctrl_w)
	AM_RANGE(0xf80000, 0xf80001) AM_READWRITE(MRA16_NOP, MWA16_NOP)	/* watchdog */
ADDRESS_MAP_END

static ADDRESS_MAP_START( jchan_sub, ADDRESS_SPACE_PROGRAM, 16 )
	AM_RANGE(0x000000, 0x0fffff) AM_ROM
	AM_RANGE(0x100000, 0x10ffff) AM_RAM	/* Work RAM */
	AM_RANGE(0x400000, 0x403fff) AM_READWRITE(jchan_shared_r, jchan_sub_shared_w)	/* shared with the main CPU */
	AM_RANGE(0x500000, 0x503fff) AM_READWRITE(jchan_view2_r, jchan_view2_w)	/* VIEW2 tilemaps */
	AM_RANGE(0x600000, 0x60001f) AM_READWRITE(jchan_view2_regs_r, jchan_view2_regs_w)
	AM_RANGE(0x700000, 0x703fff) AM_RAM AM_BASE(&jchan_spriteram[1]) AM_SIZE(&jchan_spriteram_size[1])	/* background sprites */
	AM_RANGE(0x780000, 0x78003f) AM_READWRITE(MRA16_RAM, jchan_spriteregs_1_w) AM_BASE(&jchan_sprregs[1])
	AM_RANGE(0x800000, 0x800001) AM_WRITE(YMZ280B_register_0_lsb_w)	/* sound */
	AM_RANGE(0x800002, 0x800003) AM_WRITE(YMZ280B_data_0_lsb_w)
	AM_RANGE(0xa00000, 0xa00001) AM_READWRITE(MRA16_NOP, MWA16_NOP)	/* watchdog */
ADDRESS_MAP_END


/***************************************************************************

    Inputs

***************************************************************************/

/* BUTTON1 : weak punch - BUTTON2 : strong punch - BUTTON3 : weak kick - BUTTON 4 : strong kick */
INPUT_PORTS_START( jchan )
	PORT_START	/* (0) $f00000.w (-> $2000b1.b) */
	PORT_BIT( 0x00ff, IP_ACTIVE_HIGH, IPT_UNUSED )	/* not mapped: read as 0, as in MAME */
	PORT_BIT( 0x0100, IP_ACTIVE_LOW, IPT_JOYSTICK_UP    | IPF_8WAY | IPF_PLAYER1 )
	PORT_BIT( 0x0200, IP_ACTIVE_LOW, IPT_JOYSTICK_DOWN  | IPF_8WAY | IPF_PLAYER1 )
	PORT_BIT( 0x0400, IP_ACTIVE_LOW, IPT_JOYSTICK_LEFT  | IPF_8WAY | IPF_PLAYER1 )
	PORT_BIT( 0x0800, IP_ACTIVE_LOW, IPT_JOYSTICK_RIGHT | IPF_8WAY | IPF_PLAYER1 )
	PORT_BIT( 0x1000, IP_ACTIVE_LOW, IPT_BUTTON1 | IPF_PLAYER1 )
	PORT_BIT( 0x2000, IP_ACTIVE_LOW, IPT_BUTTON2 | IPF_PLAYER1 )
	PORT_BIT( 0x4000, IP_ACTIVE_LOW, IPT_SPECIAL )	/* button 3 with the 3+1 layout */
	PORT_BIT( 0x8000, IP_ACTIVE_LOW, IPT_UNKNOWN )

	PORT_START	/* (1) $f00002.w (-> $2000b5.b) */
	PORT_BIT( 0x00ff, IP_ACTIVE_HIGH, IPT_UNUSED )	/* not mapped: read as 0, as in MAME */
	PORT_BIT( 0x0100, IP_ACTIVE_LOW, IPT_JOYSTICK_UP    | IPF_8WAY | IPF_PLAYER2 )
	PORT_BIT( 0x0200, IP_ACTIVE_LOW, IPT_JOYSTICK_DOWN  | IPF_8WAY | IPF_PLAYER2 )
	PORT_BIT( 0x0400, IP_ACTIVE_LOW, IPT_JOYSTICK_LEFT  | IPF_8WAY | IPF_PLAYER2 )
	PORT_BIT( 0x0800, IP_ACTIVE_LOW, IPT_JOYSTICK_RIGHT | IPF_8WAY | IPF_PLAYER2 )
	PORT_BIT( 0x1000, IP_ACTIVE_LOW, IPT_BUTTON1 | IPF_PLAYER2 )
	PORT_BIT( 0x2000, IP_ACTIVE_LOW, IPT_BUTTON2 | IPF_PLAYER2 )
	PORT_BIT( 0x4000, IP_ACTIVE_LOW, IPT_SPECIAL )	/* button 3 with the 3+1 layout */
	PORT_BIT( 0x8000, IP_ACTIVE_LOW, IPT_UNKNOWN )

	PORT_START	/* (2) $f00004.b */
	PORT_BIT( 0x00ff, IP_ACTIVE_HIGH, IPT_UNUSED )	/* not mapped: read as 0, as in MAME */
	PORT_BIT( 0x0100, IP_ACTIVE_LOW, IPT_START1 )
	PORT_BIT( 0x0200, IP_ACTIVE_LOW, IPT_START2 )
	PORT_BIT_IMPULSE( 0x0400, IP_ACTIVE_LOW, IPT_COIN1, 2 )
	PORT_BIT_IMPULSE( 0x0800, IP_ACTIVE_LOW, IPT_COIN2, 2 )
	PORT_BITX(0x1000, IP_ACTIVE_LOW, IPT_SERVICE, "Test", KEYCODE_F1, IP_JOY_NONE )
	PORT_BIT( 0x2000, IP_ACTIVE_LOW, IPT_TILT )
	PORT_BIT( 0x4000, IP_ACTIVE_LOW, IPT_SERVICE1 )
	PORT_BIT( 0x8000, IP_ACTIVE_LOW, IPT_UNKNOWN )

	PORT_START	/* (3) $f00006.b */
	PORT_BIT( 0x00ff, IP_ACTIVE_HIGH, IPT_UNUSED )	/* not mapped: read as 0, as in MAME */
	PORT_BIT( 0x0f00, IP_ACTIVE_LOW, IPT_SPECIAL )	/* buttons 3 and 4, see jchan_ctrl_r */
	PORT_BIT( 0x1000, IP_ACTIVE_LOW, IPT_UNKNOWN )	/* duplicated Player 1 Button 4 (whatever the layout is) */
	PORT_BIT( 0x2000, IP_ACTIVE_LOW, IPT_UNKNOWN )	/* duplicated Player 2 Button 4 (whatever the layout is) */
	PORT_BIT( 0xc000, IP_ACTIVE_LOW, IPT_UNKNOWN )

	PORT_START	/* (4) buttons 3 and 4 */
	PORT_BIT( 0x01, IP_ACTIVE_LOW, IPT_BUTTON3 | IPF_PLAYER1 )
	PORT_BIT( 0x02, IP_ACTIVE_LOW, IPT_BUTTON4 | IPF_PLAYER1 )
	PORT_BIT( 0x04, IP_ACTIVE_LOW, IPT_BUTTON3 | IPF_PLAYER2 )
	PORT_BIT( 0x08, IP_ACTIVE_LOW, IPT_BUTTON4 | IPF_PLAYER2 )
	PORT_BIT( 0xf0, IP_ACTIVE_HIGH, IPT_UNUSED )

	PORT_START	/* (5) provided by the MCU - $200098.b <- $300200 */
	PORT_BIT( 0x00ff, IP_ACTIVE_HIGH, IPT_UNUSED )	/* not mapped: read as 0, as in MAME */
	PORT_SERVICE( 0x0100, IP_ACTIVE_LOW )
	PORT_DIPNAME( 0x0200, 0x0200, DEF_STR( Flip_Screen ) )
	PORT_DIPSETTING(      0x0200, DEF_STR( Off ) )
	PORT_DIPSETTING(      0x0000, DEF_STR( On ) )
	PORT_DIPNAME( 0x0400, 0x0000, DEF_STR( Demo_Sounds ) )
	PORT_DIPSETTING(      0x0400, DEF_STR( Off ) )
	PORT_DIPSETTING(      0x0000, DEF_STR( On ) )
	PORT_DIPNAME( 0x0800, 0x0800, "Sound" )
	PORT_DIPSETTING(      0x0000, "Mono" )
	PORT_DIPSETTING(      0x0800, "Stereo" )
	PORT_DIPNAME( 0x1000, 0x1000, DEF_STR( Free_Play ) )
	PORT_DIPSETTING(      0x1000, DEF_STR( Off ) )
	PORT_DIPSETTING(      0x0000, DEF_STR( On ) )
	PORT_DIPNAME( 0x2000, 0x0000, "Blood Mode" )
	PORT_DIPSETTING(      0x2000, "Normal" )
	PORT_DIPSETTING(      0x0000, "High" )
	PORT_DIPNAME( 0x4000, 0x4000, "Special Prize Available" )
	PORT_DIPSETTING(      0x4000, DEF_STR( No ) )
	PORT_DIPSETTING(      0x0000, DEF_STR( Yes ) )
	PORT_DIPNAME( 0x8000, 0x8000, "Buttons Layout" )
	PORT_DIPSETTING(      0x8000, "3+1" )
	PORT_DIPSETTING(      0x0000, "2+2" )
INPUT_PORTS_END

INPUT_PORTS_START( jchan2 )
	PORT_START	/* (0) $f00000.w */
	PORT_BIT( 0x00ff, IP_ACTIVE_HIGH, IPT_UNUSED )	/* not mapped: read as 0, as in MAME */
	PORT_BIT( 0x0100, IP_ACTIVE_LOW, IPT_JOYSTICK_UP    | IPF_8WAY | IPF_PLAYER1 )
	PORT_BIT( 0x0200, IP_ACTIVE_LOW, IPT_JOYSTICK_DOWN  | IPF_8WAY | IPF_PLAYER1 )
	PORT_BIT( 0x0400, IP_ACTIVE_LOW, IPT_JOYSTICK_LEFT  | IPF_8WAY | IPF_PLAYER1 )
	PORT_BIT( 0x0800, IP_ACTIVE_LOW, IPT_JOYSTICK_RIGHT | IPF_8WAY | IPF_PLAYER1 )
	PORT_BIT( 0x1000, IP_ACTIVE_LOW, IPT_BUTTON1 | IPF_PLAYER1 )
	PORT_BIT( 0x2000, IP_ACTIVE_LOW, IPT_BUTTON2 | IPF_PLAYER1 )
	PORT_BIT( 0x4000, IP_ACTIVE_LOW, IPT_SPECIAL )
	PORT_BIT( 0x8000, IP_ACTIVE_LOW, IPT_UNKNOWN )

	PORT_START	/* (1) $f00002.w */
	PORT_BIT( 0x00ff, IP_ACTIVE_HIGH, IPT_UNUSED )	/* not mapped: read as 0, as in MAME */
	PORT_BIT( 0x0100, IP_ACTIVE_LOW, IPT_JOYSTICK_UP    | IPF_8WAY | IPF_PLAYER2 )
	PORT_BIT( 0x0200, IP_ACTIVE_LOW, IPT_JOYSTICK_DOWN  | IPF_8WAY | IPF_PLAYER2 )
	PORT_BIT( 0x0400, IP_ACTIVE_LOW, IPT_JOYSTICK_LEFT  | IPF_8WAY | IPF_PLAYER2 )
	PORT_BIT( 0x0800, IP_ACTIVE_LOW, IPT_JOYSTICK_RIGHT | IPF_8WAY | IPF_PLAYER2 )
	PORT_BIT( 0x1000, IP_ACTIVE_LOW, IPT_BUTTON1 | IPF_PLAYER2 )
	PORT_BIT( 0x2000, IP_ACTIVE_LOW, IPT_BUTTON2 | IPF_PLAYER2 )
	PORT_BIT( 0x4000, IP_ACTIVE_LOW, IPT_SPECIAL )
	PORT_BIT( 0x8000, IP_ACTIVE_LOW, IPT_UNKNOWN )

	PORT_START	/* (2) $f00004.b */
	PORT_BIT( 0x00ff, IP_ACTIVE_HIGH, IPT_UNUSED )	/* not mapped: read as 0, as in MAME */
	PORT_BIT( 0x0100, IP_ACTIVE_LOW, IPT_START1 )
	PORT_BIT( 0x0200, IP_ACTIVE_LOW, IPT_START2 )
	PORT_BIT_IMPULSE( 0x0400, IP_ACTIVE_LOW, IPT_COIN1, 2 )
	PORT_BIT_IMPULSE( 0x0800, IP_ACTIVE_LOW, IPT_COIN2, 2 )
	PORT_BITX(0x1000, IP_ACTIVE_LOW, IPT_SERVICE, "Test", KEYCODE_F1, IP_JOY_NONE )
	PORT_BIT( 0x2000, IP_ACTIVE_LOW, IPT_TILT )
	PORT_BIT( 0x4000, IP_ACTIVE_LOW, IPT_SERVICE1 )
	PORT_BIT( 0x8000, IP_ACTIVE_LOW, IPT_UNKNOWN )

	PORT_START	/* (3) $f00006.b */
	PORT_BIT( 0x00ff, IP_ACTIVE_HIGH, IPT_UNUSED )	/* not mapped: read as 0, as in MAME */
	PORT_BIT( 0x0f00, IP_ACTIVE_LOW, IPT_SPECIAL )
	PORT_BIT( 0xf000, IP_ACTIVE_LOW, IPT_UNKNOWN )

	PORT_START	/* (4) buttons 3 and 4 */
	PORT_BIT( 0x01, IP_ACTIVE_LOW, IPT_BUTTON3 | IPF_PLAYER1 )
	PORT_BIT( 0x02, IP_ACTIVE_LOW, IPT_BUTTON4 | IPF_PLAYER1 )
	PORT_BIT( 0x04, IP_ACTIVE_LOW, IPT_BUTTON3 | IPF_PLAYER2 )
	PORT_BIT( 0x08, IP_ACTIVE_LOW, IPT_BUTTON4 | IPF_PLAYER2 )
	PORT_BIT( 0xf0, IP_ACTIVE_HIGH, IPT_UNUSED )

	PORT_START	/* (5) provided by the MCU */
	PORT_BIT( 0x00ff, IP_ACTIVE_HIGH, IPT_UNUSED )	/* not mapped: read as 0, as in MAME */
	PORT_SERVICE( 0x0100, IP_ACTIVE_LOW )
	PORT_DIPNAME( 0x0200, 0x0200, DEF_STR( Flip_Screen ) )
	PORT_DIPSETTING(      0x0200, DEF_STR( Off ) )
	PORT_DIPSETTING(      0x0000, DEF_STR( On ) )
	PORT_DIPNAME( 0x0400, 0x0000, DEF_STR( Demo_Sounds ) )
	PORT_DIPSETTING(      0x0400, DEF_STR( Off ) )
	PORT_DIPSETTING(      0x0000, DEF_STR( On ) )
	PORT_DIPNAME( 0x0800, 0x0800, "Sound" )
	PORT_DIPSETTING(      0x0000, "Mono" )
	PORT_DIPSETTING(      0x0800, "Stereo" )
	PORT_DIPNAME( 0x1000, 0x1000, DEF_STR( Free_Play ) )
	PORT_DIPSETTING(      0x1000, DEF_STR( Off ) )
	PORT_DIPSETTING(      0x0000, DEF_STR( On ) )
	PORT_DIPNAME( 0x2000, 0x0000, "Blood Mode" )
	PORT_DIPSETTING(      0x2000, "Normal" )
	PORT_DIPSETTING(      0x0000, "High" )
	PORT_DIPNAME( 0x4000, 0x4000, DEF_STR( Unused ) )	/* only read in the "test mode" ("Input Test" screen) */
	PORT_DIPSETTING(      0x4000, DEF_STR( Off ) )
	PORT_DIPSETTING(      0x0000, DEF_STR( On ) )
	PORT_DIPNAME( 0x8000, 0x8000, "Buttons Layout" )
	PORT_DIPSETTING(      0x8000, "3+1" )
	PORT_DIPSETTING(      0x0000, "2+2" )
INPUT_PORTS_END


/***************************************************************************

    Machine driver

***************************************************************************/

/* VIEW2 tiles: 16x16x4 made of four 8x8 blocks, packed (the nibbles are swapped at init) */
static struct GfxLayout layout_16x16x4 =
{
	16,16,
	RGN_FRAC(1,1),
	4,
	{ STEP4(0,1) },
	{ STEP8(8*8*4*0,4),   STEP8(8*8*4*1,4)   },
	{ STEP8(8*8*4*0,8*4), STEP8(8*8*4*2,8*4) },
	16*16*4
};

static struct GfxDecodeInfo jchan_gfxdecodeinfo[] =
{
	{ REGION_GFX3, 0, &layout_16x16x4, 0, 0x40 },
	{ -1 }
};

static struct YMZ280Binterface jchan_ymz280b_intf =
{
	1,
	{ 16000000 },
	{ REGION_SOUND1 },
	{ YM3012_VOL(50,MIXER_PAN_LEFT,50,MIXER_PAN_RIGHT) },	/* the level of MAME 0.264 */
	{ 0 }
};

static MACHINE_DRIVER_START( jchan )

	/* basic machine hardware */
	MDRV_CPU_ADD(M68000, 16000000)
	MDRV_CPU_PROGRAM_MAP(jchan_main, 0)

	MDRV_CPU_ADD(M68000, 16000000)
	MDRV_CPU_PROGRAM_MAP(jchan_sub, 0)

	MDRV_FRAMES_PER_SECOND(28636363.0/4/460/261)
	MDRV_VBLANK_DURATION(DEFAULT_REAL_60HZ_VBLANK_DURATION)

	MDRV_INTERLEAVE(261)	/* MAME runs a scanline timer: the CPUs are synchronized every line */

	MDRV_MACHINE_INIT(jchan)
	MDRV_NVRAM_HANDLER(kaneko_toybox)

	/* video hardware */
	MDRV_VIDEO_ATTRIBUTES(VIDEO_TYPE_RASTER)
	MDRV_SCREEN_SIZE(320, 240)
	MDRV_VISIBLE_AREA(0, 320-1, 0, 240-1)
	MDRV_GFXDECODE(jchan_gfxdecodeinfo)
	MDRV_PALETTE_LENGTH(0x8000)

	MDRV_VIDEO_START(jchan)
	MDRV_VIDEO_UPDATE(jchan)

	/* sound hardware */
	MDRV_SOUND_ATTRIBUTES(SOUND_SUPPORTS_STEREO)
	MDRV_SOUND_ADD(YMZ280B, jchan_ymz280b_intf)
MACHINE_DRIVER_END


/***************************************************************************

    ROMs

***************************************************************************/

#define JCHAN_COMMON_GFX \
	ROM_REGION( 0x2000000, REGION_GFX1, 0 ) /* SPA GFX */ \
	ROM_LOAD( "jc-100-00.179", 0x0000000, 0x0400000, CRC(578d928c) SHA1(1cfe04f9b02c04f95a85d6fe7c4306a535ff969f) ) /* SPA0 kaneko logo */ \
	ROM_LOAD( "jc-101-00.180", 0x0400000, 0x0400000, CRC(7f5e1aca) SHA1(66ed3deedfd55d88e7dcd017b9c2ce523ccb421a) ) /* SPA1 */ \
	ROM_LOAD( "jc-102-00.181", 0x0800000, 0x0400000, CRC(72caaa68) SHA1(f6b98aa949768a306ac9bc5f9c05a1c1a3fb6c3f) ) /* SPA2 */ \
	ROM_LOAD( "jc-103-00.182", 0x0c00000, 0x0400000, CRC(4e9e9fc9) SHA1(bf799cdee930b7f71aea4d55c3dd6a760f7478bb) ) /* SPA3 title logo? + char select */ \
	ROM_LOAD( "jc-104-00.183", 0x1000000, 0x0200000, CRC(6b2a2e93) SHA1(e34010e39043b67493bcb23a04828ab7cda8ba4d) ) /* SPA4 */ \
	ROM_LOAD( "jc-105-00.184", 0x1200000, 0x0200000, CRC(73cad1f0) SHA1(5dbe4e318948e4f74bfc2d0d59455d43ba030c0d) ) /* SPA5 */ \
	ROM_LOAD( "jc-108-00.185", 0x1400000, 0x0200000, CRC(67dd1131) SHA1(96f334378ae0267bdb3dc528635d8d03564bd859) ) /* SPA6 text */

#define JCHAN_COMMON_BG_SOUND \
	ROM_REGION( 0x1000000, REGION_GFX2, 0 ) /* SPB GFX (background sprites) */ \
	ROM_LOAD( "jc-106-00.171", 0x000000, 0x200000, CRC(bc65661b) SHA1(da28b8fcd7c7a0de427a54be2cf41a1d6a295164) ) /* SPB0 */ \
	ROM_LOAD( "jc-107-00.172", 0x200000, 0x200000, CRC(92a86e8b) SHA1(c37eddbc9d84239deb543504e27b5bdaf2528f79) ) /* SPB1 */ \
	ROM_REGION( 0x100000, REGION_GFX3, 0 ) /* BG GFX */ \
	ROM_LOAD( "jc-200.00", 0x000000, 0x100000, CRC(1f30c24e) SHA1(0c413fc67c3ec020e6786e7157d82aa242c8d2ad) ) \
	ROM_REGION( 0x1000000, REGION_SOUND1, 0 ) /* Audio */ \
	ROM_LOAD( "jc-301-00.85", 0x000000, 0x100000, CRC(9c5b3077) SHA1(db9a31e1c65d9f12d0f2fb316ced48a02aae089d) ) \
	ROM_RELOAD(               0x100000, 0x100000 ) \
	ROM_LOAD( "jc-300-00.84", 0x200000, 0x200000, CRC(13d5b1eb) SHA1(b047594d0f1a71d89b8f072879ccba480f54a483) )

ROM_START( jchan )
	ROM_REGION( 0x200000, REGION_CPU1, 0 ) /* 68000 Code */
	ROM_LOAD16_BYTE( "jm01x4.u67", 0x000001, 0x080000, CRC(ace80563) SHA1(1d2774935aa046f258682c953f788cf95348bb0c) ) /* rev 4? */
	ROM_LOAD16_BYTE( "jm00x4.u68", 0x000000, 0x080000, CRC(08172186) SHA1(7d6ade633bec18c4b2bbd54648c2e141fe925fbe) ) /* rev 4? */
	ROM_LOAD16_BYTE( "jm11x3.u69", 0x100001, 0x080000, CRC(d2e3f913) SHA1(db2d790fba5351660a9525f545ab1b23dfe319b0) )
	ROM_LOAD16_BYTE( "jm10x3.u70", 0x100000, 0x080000, CRC(ee08fee1) SHA1(5514bd8c625bc7cf8dd5da2f76b760716609b925) )

	ROM_REGION( 0x100000, REGION_CPU2, 0 ) /* 68000 Code */
	ROM_LOAD16_BYTE( "jsp1x4.u86", 0x000001, 0x080000, CRC(787939d0) SHA1(9d896834bc5f14cd759dd8fcfff3f15e97139238) ) /* rev 4? */
	ROM_LOAD16_BYTE( "jsp0x4.u87", 0x000000, 0x080000, CRC(1b27383e) SHA1(eaea9722195d0356e5996d7648f31cffc07d3d9a) ) /* rev 4? */

	JCHAN_COMMON_GFX
	ROM_LOAD16_BYTE( "jcs0x3.164", 0x1600000, 0x040000, CRC(9a012cbc) SHA1(b3e7390220c90d55dccfb96397f0af73925e36f9) ) /* SPA-7A female portraits */
	ROM_LOAD16_BYTE( "jcs1x3.165", 0x1600001, 0x040000, CRC(57ae7c8d) SHA1(4086f638c2aabcee84e838243f0fd15cec5c040d) ) /* SPA-7B female portraits */

	JCHAN_COMMON_BG_SOUND
	ROM_LOAD( "jcw0x0.u56",   0x400000, 0x040000, CRC(bcf25c2a) SHA1(b57a563ab5c05b05d133eed3d099c4de997f37e4) )

	ROM_REGION( 0x020000, REGION_USER1, 0 ) /* MCU Data (byte swapped by kaneko_toybox_init, as current MAME loads it) */
	ROM_LOAD( "jcd0x2.u13", 0x000000, 0x020000, CRC(011dae3e) SHA1(348c5d4465d92be437f097e89e924d36cc681fc2) ) /* rev 2? */
ROM_END

ROM_START( jchana )
	ROM_REGION( 0x200000, REGION_CPU1, 0 ) /* 68000 Code */
	ROM_LOAD16_BYTE( "jm01x3.u67", 0x000001, 0x080000, CRC(c0adb141) SHA1(de265e1da06e723492e0c2465cd04e25ce1c237f) ) /* rev 3? */
	ROM_LOAD16_BYTE( "jm00x3.u68", 0x000000, 0x080000, CRC(b1aadc5a) SHA1(0a93693088c0a4b8a79159fb0ebac47d5556d800) ) /* rev 3? */
	ROM_LOAD16_BYTE( "jm11x3.u69", 0x100001, 0x080000, CRC(d2e3f913) SHA1(db2d790fba5351660a9525f545ab1b23dfe319b0) )
	ROM_LOAD16_BYTE( "jm10x3.u70", 0x100000, 0x080000, CRC(ee08fee1) SHA1(5514bd8c625bc7cf8dd5da2f76b760716609b925) )

	ROM_REGION( 0x100000, REGION_CPU2, 0 ) /* 68000 Code */
	ROM_LOAD16_BYTE( "jsp1x3.u86", 0x000001, 0x080000, CRC(d15d2b8e) SHA1(e253f2d64fee6627f68833b441f41ea6bbb3ab07) ) /* rev 3? */
	ROM_LOAD16_BYTE( "jsp0x3.u87", 0x000000, 0x080000, CRC(ebec50b1) SHA1(57d7bd728349c2b9d662bcf20a3be92902cb3ffb) ) /* rev 3? */

	JCHAN_COMMON_GFX
	ROM_LOAD16_BYTE( "jcs0x3.164", 0x1600000, 0x040000, CRC(9a012cbc) SHA1(b3e7390220c90d55dccfb96397f0af73925e36f9) ) /* SPA-7A female portraits */
	ROM_LOAD16_BYTE( "jcs1x3.165", 0x1600001, 0x040000, CRC(57ae7c8d) SHA1(4086f638c2aabcee84e838243f0fd15cec5c040d) ) /* SPA-7B female portraits */

	JCHAN_COMMON_BG_SOUND
	ROM_LOAD( "jcw0x0.u56",   0x400000, 0x040000, CRC(bcf25c2a) SHA1(b57a563ab5c05b05d133eed3d099c4de997f37e4) )

	ROM_REGION( 0x020000, REGION_USER1, 0 ) /* MCU Data (byte swapped by kaneko_toybox_init, as current MAME loads it) */
	ROM_LOAD( "jcd0x1.u13", 0x000000, 0x020000, CRC(2a41da9c) SHA1(7b1ba0efc0544e276196b9605df1881fde871708) ) /* rev 1? */
ROM_END

ROM_START( jchan2 ) /* Some kind of semi-sequel? Mask ROMs dumped and confirmed to be the same */
	ROM_REGION( 0x200000, REGION_CPU1, 0 ) /* 68000 Code */
	ROM_LOAD16_BYTE( "j2p1x1.u67", 0x000001, 0x080000, CRC(5448c4bc) SHA1(447835275d5454f86a51879490a6b22b06a23e81) )
	ROM_LOAD16_BYTE( "j2p1x2.u68", 0x000000, 0x080000, CRC(52104ab9) SHA1(d6647e628662bdb832270540ece18b265b7ce62d) )
	ROM_LOAD16_BYTE( "j2p1x3.u69", 0x100001, 0x080000, CRC(8763ebca) SHA1(daf6af42a34802ef9aa996e340e218779bad695f) )
	ROM_LOAD16_BYTE( "j2p1x4.u70", 0x100000, 0x080000, CRC(0f8e5e69) SHA1(1f71042458f76b7d99382db6412fb6c362cd3ded) )

	ROM_REGION( 0x100000, REGION_CPU2, 0 ) /* 68000 Code */
	ROM_LOAD16_BYTE( "j2p1x5.u86", 0x000001, 0x080000, CRC(dc897725) SHA1(d3e94bac96497deb2f79996c2d4a349f6da5b1d6) )
	ROM_LOAD16_BYTE( "j2p1x6.u87", 0x000000, 0x080000, CRC(594224f9) SHA1(bc546a98c5f3c5b08f521c54a4b0e9e2cdf83ced) )

	JCHAN_COMMON_GFX
	ROM_LOAD16_BYTE( "j2g1x1.164", 0x1600000, 0x080000, CRC(66a7ea6a) SHA1(605cbc1eb50fb0decbea790f2a11e999d5fde762) ) /* SPA-7A female portraits */
	ROM_LOAD16_BYTE( "j2g1x2.165", 0x1600001, 0x080000, CRC(660e770c) SHA1(1e385a6ee83559b269d2179e6c247238c0f3c850) ) /* SPA-7B female portraits */

	JCHAN_COMMON_BG_SOUND
	ROM_LOAD( "j2m1x1.u56",   0x400000, 0x040000, CRC(baf6e25e) SHA1(6b02f3eb1eafcd43022a9f60f98573d02277adfe) )

	ROM_REGION( 0x020000, REGION_USER1, 0 ) /* MCU data */
	ROM_LOAD( "j2d1x1.u13", 0x000000, 0x020000, CRC(b2b7fc90) SHA1(1b90c13bb41a313c4ed791a15d56073a7c29928b) )
ROM_END


static DRIVER_INIT( jchan )
{
	UINT8 *tiles = memory_region(REGION_GFX3);
	int i;

	/* the VIEW2 tiles are packed with the low nibble first */
	for (i = 0; i < memory_region_length(REGION_GFX3); i++)
		tiles[i] = (tiles[i] >> 4) | (tiles[i] << 4);

	kaneko_toybox_init(REGION_USER1, 5);
	skns_sprite_kludge(0, 0);

	state_save_register_int("jchan", 0, "irq_sub_enable", &jchan_irq_sub_enable);
	state_save_register_UINT16("jchan", 0, "ctrl", jchan_ctrl, 4);
	state_save_register_UINT16("jchan", 0, "mainsub_shared", jchan_mainsub_shared_ram, 0x4000/2);
}


GAMEX( 1995, jchan,  0,     jchan, jchan,  jchan, ROT0, "Kaneko", "Jackie Chan - The Kung-Fu Master (rev 4?)", GAME_IMPERFECT_GRAPHICS | GAME_NO_COCKTAIL )
GAMEX( 1995, jchana, jchan, jchan, jchan,  jchan, ROT0, "Kaneko", "Jackie Chan - The Kung-Fu Master (rev 3?)", GAME_IMPERFECT_GRAPHICS | GAME_NO_COCKTAIL )
GAMEX( 1995, jchan2, 0,     jchan, jchan2, jchan, ROT0, "Kaneko", "Jackie Chan in Fists of Fire",              GAME_IMPERFECT_GRAPHICS | GAME_NO_COCKTAIL )
