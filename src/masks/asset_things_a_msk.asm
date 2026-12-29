; sp.py asset: gfx/things_a.msk
; symbol: things_a_msk
; Written by sp.py asset add --no-size. Remove it with: sp.py asset remove things_a_msk masks
; things_a_msk is the first byte of gfx/things_a.msk. No length is stored after the data.

SECTION BANK_17

PUBLIC _things_a_msk

_things_a_msk:
    BINARY "../../gfx/things_a.msk"
