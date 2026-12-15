; Four original rotor phases, both flame patterns, and the four $18254 bursts.
; HeliScreenX/Y are the projected centre. HeliSprite applies signed edge
; clipping and enforces the SAT limit for each visible 16x16 component.
HeliFallRequested equ 0cf47h        ; zero or a row index plus one
HeliFallPage      equ 0cf48h
HeliFlamePhase    equ 0cf49h
HeliBurnPalette   equ 0cf4ah

HeliDrawFall:
        ld a,(HeliNativeZoom)
        ld b,0                       ; 78 px, the hit in the recording is at divisor 105
        cp 120
        jr c,HeliDrawFlame
        ld b,8                       ; 60 px
        cp 158
        jr c,HeliDrawFlame
        ld b,16                      ; 44 px just before divisor 192
HeliDrawFlame:
        ld hl,HeliFlamePhase
        ld a,(Frames)
        and 31                       ; $18268 advances the flame on global tick multiples of 32
        jr nz,HeliDrawRotor
        ld a,(hl)
        xor 1
        ld (hl),a
HeliDrawRotor:
        ld a,(HeliRotorPhase)
        and 3
        add a,a
        or (hl)
        or b
        jr HeliDrawBurnRow

HeliDrawImpact:
        ld a,(HeliFallTicks)         ; remaining ticks 64..1, native ages 0..63
        ld b,24
        cp 57
        jr nc,HeliImpactPose
        inc b
        cp 49
        jr nc,HeliImpactPose
        inc b
        cp 33
        jr nc,HeliImpactPose
        inc b
HeliImpactPose:
        ld a,b
HeliDrawBurnRow:
        push af
        push ix
        add a,a
        ld e,a
        ld d,0
        ld hl,HeliFallPoses
        add hl,de
        ld e,(hl)
        inc hl
        ld d,(hl)
        push de
        pop iy
        ld b,(iy+0)
        ld a,(iy+1)
        ld (HeliBurnPalette),a
        ld c,64
HeliDrawBurnPiece:
        push bc
        ld e,(iy+2)                  ; signed offsets about the projected centre
        ld a,e
        add a,a
        sbc a,a
        ld d,a
        ld hl,(HeliScreenX)
        add hl,de
        push hl
        ld e,(iy+3)
        ld a,e
        add a,a
        sbc a,a
        ld d,a
        ld hl,(HeliScreenY)
        add hl,de
        pop de
        ld a,(HeliBurnPalette)
        ld b,a
        call HeliSprite
        inc iy
        inc iy
        pop bc
        inc c
        djnz HeliDrawBurnPiece
        pop de
        push ix
        pop hl
        or a
        sbc hl,de
        pop bc
        ret z                        ; every piece clipped, no VBlank DMA needed
        ld a,b
        inc a
        ld (HeliFallRequested),a
        ld a,12
        ld (HeliSheetNext),a          ; chassis and rotor use the same published sheet
        ret
        include "heli_fall_poses.inc"
