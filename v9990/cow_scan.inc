; Run from the playfield RAM copy. Park the scan cursor in the other
; register set while an animal moves, draws or plays a sound.
CowScan:
        ld hl,CowSlots
        ld bc,20*256+CowStride
CowLoop:
        ld a,(hl)
        or a
        jr z,CowSkip
        push hl
        pop iy
        exx
        call CowActor
        exx
CowSkip:
        ld a,l
        add a,c
        ld l,a
        djnz CowLoop
        pop iy
        ret

CowActor:
        ld l,(iy+1)
        ld h,(iy+2)
        ld de,(Distance)
        or a
        sbc hl,de
        bit 7,h
        jr z,CowProjectX
        ld a,l
        cp 240
        jp c,CowRetire
CowProjectX:
        ld (CowAhead),hl
        ld l,(iy+3)
        ld h,(iy+4)
        ld b,h
        ld c,l
        ld de,(CowScreenOrigin)
        or a
        sbc hl,de
        ld a,h
        or a
        jp z,CowPosition
        inc a
        jr nz,CowOutside
        ld a,l
        cp 241
        jp nc,CowPosition
CowOutside:
        ; The X projection precedes movement. Outside -15..255 the cow
        ; cannot touch the car, even with its full 12-pixel hit radius.
        ld a,(iy+0)
        dec a
        jr z,CowOutsideStanding
        ; Keep the real position and turn cadence. Only the visible path
        ; needs a walking pattern. Rejoin it on each sixteenth step.
        ld a,(iy+6)
        and 15
        cp 15
        jp z,CowPosition
        inc (iy+6)
        ld (iy+9),0
        bit 1,(iy+0)
        jr nz,CowOutsideLeft
        inc bc
        jr CowOutsideMoved
CowOutsideLeft:
        dec bc
CowOutsideMoved:
        ld (iy+3),c
        ld (iy+4),b
        ld a,b
        cp 3
        ret c
        jp CowRetire
CowOutsideStanding:
        ; At <48px ahead all cows flee, including those outside the view.
        ; At 48..111 the widest cone is 96px. Near a screen edge retain
        ; the ordinary signed comparison with the driver's position.
        ld de,(CowAhead)
        ld a,d
        or a
        ret nz
        ld a,e
        sub 207+GameShift-PlayerY
        cp 112
        ret nc
        cp 48
        jp c,CowPosition
        ld a,(PlayerX)
        sub 96
        cp 64
        ret c
        jp CowPosition
