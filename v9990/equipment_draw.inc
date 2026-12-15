; The arcade gives the turret priority over the long grass and chassis.
; The two shield emitters sit underneath the chassis on slots 140 and 141.
DrawEquippedPlayer:
        ld a,(BazLevel)
        or a
        call nz,SelectPlayerMount
        ld a,(GrassCoverage)
        or a
        call nz,GrassPlayer
        ld hl,PickFlash
        ld a,(hl)
        or a
        jp z,PlayerNormalColor
        dec (hl)
        bit 2,(hl)
        jr nz,PlayerNormalColor
        ; White highlights from existing bank 3 instead of bank 1. Only
        ; touch the chassis records in RAM, before the normal VBlank upload.
        push ix
        call DrawArcadePlayer
        pop hl
        ld a,ixl                 ; chassis occupies less than 256 SAT bytes
PlayerFlashPart:
        cp l
        jr z,PlayerDrawSaws
        inc hl
        inc hl
        inc hl
        set 7,(hl)
        inc hl
        jr PlayerFlashPart
PlayerNormalColor:
        call DrawArcadePlayer
PlayerDrawSaws:
        ld a,(PickGear)
        bit 2,a
        ret z
        ld a,PlayerArtBank
        ld (BankReg),a
        jp DrawPlayerShield
SelectPlayerMount:
        ld a,(Stage)
        cp 2
        jp z,FreewayPlayerMount
        ld a,PlayerArtBank
        ld (BankReg),a
        jp DrawPlayerMount

; A=one-hot pickup mask; E/D=projected centre. The four 16x16 original
; icons have resident 16, 20 and 32 pixel versions. C is the arcade divisor.
DrawDropSprite:
        ld l,WeaponPoseDropSpeed
        rrca
        jr c,DropPoseFound
        inc l
        rrca
        jr c,DropPoseFound
        inc l
        rrca
        jr c,DropPoseFound
        inc l
DropPoseFound:
        ld a,c
        cp 80                   ; 128*16 / midpoint between 20 and 32
        ld a,l
        jr nc,DropTestMedium
        add a,WeaponPoseDropSpeedHigh-WeaponPoseDropSpeed
        jr WeaponArtPose
DropTestMedium:
        ld a,c
        cp 114                  ; midpoint between 16 and 20 pixels
        ld a,l
        jr nc,WeaponArtPose
        add a,WeaponPoseDropSpeedMid-WeaponPoseDropSpeed
        jr WeaponArtPose

; A=weapon pose, E/D=projected centre, C=arcade zoom divisor (128 = 1:1).
; For the shell and the large blast select pre-scaled patterns from ROM.
DrawWeaponSprite:
        cp WeaponPoseShell
        jr nz,WeaponBlastSize
        ld a,c
        cp 72
        ld a,WeaponPoseShellLarge
        jr c,WeaponArtPose
        ld a,c
        cp 108
        ld a,WeaponPoseShellMedium
        jr c,WeaponArtPose
        ld a,WeaponPoseShell
        jr WeaponArtPose
WeaponBlastSize:
        cp WeaponPoseBlast0
        jr c,WeaponArtPose
        cp WeaponPoseBlast2+1
        jr nc,WeaponArtPose
        bit 7,c
        jr nz,WeaponArtPose
        add a,WeaponPoseLargeBlast0-WeaponPoseBlast0
WeaponArtPose:
        ld l,a
        ld a,PlayerArtBank
        ld (BankReg),a
        ld h,0
        add hl,hl
        ld bc,WeaponArtTable
        add hl,bc
        ld a,(hl)
        inc hl
        ld h,(hl)
        ld l,a
        ld b,(hl)
        inc hl
        call WeaponHasRoom
        ret nc
WeaponArtPart:
        ld a,(hl)                ; signed dy, includes V9990 sprite Y bias
        inc hl
        add a,d
        ld (ix+0),a
        cp 187
        ld c,040h
        jr c,WeaponPriorityReady
        cp 216
        jr nc,WeaponPriorityReady
        set 5,c                   ; stationary HUD covers this SAT row
WeaponPriorityReady:
        ld a,(hl)
        inc hl
        ld (ix+1),a
        ld a,(hl)
        add a,a                  ; sign-extend dx, then add unsigned centre X
        sbc a,a
        ld (ix+3),a
        ld a,(hl)
        inc hl
        add a,e
        ld (ix+2),a
        ld a,(ix+3)
        adc a,0
        and 3
        or c
        ld (ix+3),a
        push de
        ld de,4
        add ix,de
        pop de
        djnz WeaponArtPart
        ret

; Only 125 entries are usable on P1. Omit a whole pose when a crowded
; frame reaches the limit, leaving the SAT and the next VRAM table intact.
; B=number of records; return carry when IX+B*4 fits.
WeaponHasRoom:
        push hl
        push de
        push ix
        pop hl
        ld a,b
        add a,a
        add a,a
        ld e,a
        ld d,0
        add hl,de
        ld de,SatBuffer+125*4+1
        or a
        sbc hl,de
        pop de
        pop hl
        ret
