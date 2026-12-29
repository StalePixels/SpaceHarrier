; sp.py asset: gfx/things.nxp
; symbol: things_nxp
; Written by sp.py asset add --no-size. Remove it with: sp.py asset remove things_nxp setup
; things_nxp is the first byte of gfx/things.nxp. No length is stored after the data.

SECTION BANK_18

PUBLIC _things_nxp

_things_nxp:
    BINARY "../../gfx/things.nxp"
