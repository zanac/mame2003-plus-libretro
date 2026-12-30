How the list of arcade games missing from mame2003-plus was made (2026-12-30):
1. `mame -listxml` (MAME 0.264) -> machines with coins, no softlist, not bios/device/mechanical, status good or imperfect, years 1975-2008.
2. Sets in the core: every DRIVER( name ) in src/driver.c of upstream master.
3. Per MAME source file: parent sets with neither themselves nor any clone in the core.
4. Names checked again by description in src/drivers (renamed sets).
missing.json holds step 3.
