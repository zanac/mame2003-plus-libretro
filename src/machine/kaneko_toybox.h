/***************************************************************************

    Kaneko "ToyBox" MCU (TBSOP01, NEC uPD78324) simulation
    From current MAME (kaneko_toybox.cpp): EEPROM, DSW and the data ROM table copies.
    Used by Gals Panic 3 and Jackie Chan.

***************************************************************************/

#ifndef KANEKO_TOYBOX_H
#define KANEKO_TOYBOX_H

extern data16_t *kaneko_toybox_mcuram;	/* the RAM shared with the MCU (AM_BASE) */

/* decrypts the data ROM (byte swapped, as current MAME loads it) and registers the state;
   dsw_port is the input port the MCU returns for its DSW command */
void kaneko_toybox_init(int mcudata_region, int dsw_port);
void kaneko_toybox_reset(void);

WRITE16_HANDLER( kaneko_toybox_mcu_com0_w );
WRITE16_HANDLER( kaneko_toybox_mcu_com1_w );
WRITE16_HANDLER( kaneko_toybox_mcu_com2_w );
WRITE16_HANDLER( kaneko_toybox_mcu_com3_w );
READ16_HANDLER( kaneko_toybox_mcu_status_r );

/* the 93C46 behind the MCU (64 x 16 bits, blank 0xffff), saved as big endian words */
NVRAM_HANDLER( kaneko_toybox );

#endif
