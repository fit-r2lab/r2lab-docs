---
title: BIOS settings
---

# BIOS settings

The BIOS installed is Phoenix SecureCore, version LV-67N Ver: 1.2; procedure to upgrade the BIOS still in the old google drive, together with the manufacturer's doc BTW

## Magic keys

* Use these keys right after you listen to the first BEEP;
* when taken into account you'll hear a second BEEP to acknowledge
  * `<DEL>` to reach the BIOS menu
  * `<F5>` to reach the boot menu

## R2lab BIOS settings

***as of oct. 2026** it is NO LONGER REQUIRED to set the storage in IDE mode*

* RESET to factory defaults
* Configure time
* Main -> Boot Features
  * quick boot enabled
* Advanced->Network configuration
  * LAN OPROM Enabled
* Boot order :
  1. the 2nd Lan interface (something like PCI LAN2)
  2. then hard drive (ssd in fact)

## Battery type

the motherboard battery is a CR2032
