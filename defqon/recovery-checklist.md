# Recovery acceptance

- Link loss and reconnection: observe fresh application messages after recovery.
- Reboot: explicitly test adjacent sends around reset and duplicate-retention boundaries; the sampled soak is not sufficient.
- Brownout and real transceiver errors: hardware acceptance, not covered here.
- Clock wrap: retain original regression; a seven-day run alone does not wrap a 32-bit millisecond clock.
