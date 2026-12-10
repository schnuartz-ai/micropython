/* Sector 20 holds the wipe record. Sector 21 contains the firmware ICR
 * written by the secure bootloader's packaging tools; leave it untouched. */
_specter_wipe_start = 0x08180000;
