; sp.py asset: gfx/things_b.msk
; symbol: things_b_msk
; Written by sp.py asset add --no-size. Remove it with: sp.py asset remove things_b_msk setup
; things_b_msk is the first byte of gfx/things_b.msk. No length is stored after the data.

SECTION BANK_18

PUBLIC _things_b_msk

_things_b_msk:
    BINARY "../../gfx/things_b.msk"
