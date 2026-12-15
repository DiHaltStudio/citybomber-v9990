; PlayerArtBank is mapped by the fixed entry before emitting these poses.
DrawPlayerShield:
        ld a,(DriveJumpHeight)
        add a,15
        and 0f0h
        rrca
        rrca
        rrca
        rrca                     ; shield emitters move apart during a jump
        ld b,a
        ld hl,ShieldTile*256+(ShieldDX & 255)
        ld a,(Frames)
        bit 1,a
        ld a,PlayerY-9+ShieldDY
        jr z,ShieldFitted
        ld hl,ShieldFlashTile*256+(ShieldFlashDX & 255)
        ld a,PlayerY-9+ShieldFlashDY
ShieldFitted:
        sub b
        ld (ix+0),a
        ld (ix+4),a
        ld (ix+1),h
        ld (ix+5),h
        ld a,(PlayerX)
        inc a
        sub b
        add a,l                  ; both native shield pieces have a negative dx
        ld (ix+2),a
        ld a,043h
        adc a,0
        and 043h
        ld (ix+3),a
        ld a,(PlayerX)
        add a,14
        add a,b
        add a,l
        ld (ix+6),a
        ld a,043h
        adc a,0
        and 043h
        ld (ix+7),a
        ld de,8
        add ix,de
        ret

DrawPlayerMount:
        ld a,(DriveSpin)
        or a
        ret nz                   ; the turret has no rotating poses for the oil skid
        ld hl,MountTile*256+(MountDX & 255)
        ld b,PlayerY+MountDY
        ld a,(FireEdge)
        or a
        jr z,MountFitted
        ld a,(Keys)
        and 090h
        cp 010h
        jr nz,MountRightCheck
        ld hl,MountLeftTile*256+(MountLeftDX & 255)
        ld b,PlayerY+MountLeftDY
        jr MountFitted
MountRightCheck:
        cp 080h
        jr nz,MountFitted
        ld hl,MountRightTile*256+(MountRightDX & 255)
        ld b,PlayerY+MountRightDY
MountFitted:
        ld a,(DriveNoseUp)
        or a
        ld a,b
        jr z,MountHeightReady
        add a,12
MountHeightReady:
        ld (ix+0),a
        ld (ix+1),h
        ld a,(PlayerX)
        add a,8
        add a,l
        ld (ix+2),a
        ld a,043h
        adc a,0
        and 043h
        ld (ix+3),a
        ld de,4
        add ix,de
        ret
