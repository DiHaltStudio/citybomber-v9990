; Base gun ($8f0c, $91d2, $92d2). Position is the sprite's centre in pixels.
; Call ShotStep once per driving tick with A=fire press edge, B=car Y, C=car X.
ShotTTL     equ 0c110h          ; 17 on spawn, 0 when hidden
ShotPosX    equ 0c111h          ; 8.8 screen coordinate
ShotX       equ ShotPosX+1
ShotPosY    equ 0c113h
ShotY       equ ShotPosY+1
ShotDX      equ 0c115h
ShotDY      equ 0c117h
ShotWorldX  equ 0c119h          ; native integer world X, plus fraction at ShotPosX

ShotReset:
        xor a
        ld (BazLevel),a
ShotClearFlight:
        xor a
        ld (BazState),a
        ld (BazFragMask),a
        ld (ShotTTL),a
        ret

ShotStep:
        ld d,a
        ld a,(BazLevel)
        or a
        ld a,d
        jr z,ShotBasicStep
        push bc
        call BazStep
        pop bc
        xor a                   ; mounted launcher consumes the fire edge at $8e80
ShotBasicStep:
        push af
        push bc
        ld hl,ShotTTL
        ld a,(hl)
        or a
        jr z,ShotCheckTrigger
        dec (hl)
        jr z,ShotCheckTrigger
        ; $91EC advances world coordinates. $920A subtracts the current
        ; camera and retires projectiles that leave its 256-pixel window.
        ld hl,(ShotDX)
        ld a,(ShotPosX)
        add a,l
        ld (ShotPosX),a
        ld a,h
        adc a,0
        ld e,a
        rlca
        sbc a,a
        ld d,a
        ld hl,(ShotWorldX)
        add hl,de
        ld (ShotWorldX),hl
        ld de,(CameraWorld)
        or a
        sbc hl,de
        ld a,h
        or a
        jr nz,ShotLeftView
        ld a,l
        ld (ShotX),a
        ld hl,(ShotPosY)
        ld de,(ShotDY)
        add hl,de
        ; $91D2 adds the current forward velocity to the bullet in world
        ; space. In screen coordinates this leaves scroll minus velocity.
        ld de,(DriveSpeed)
        or a
        sbc hl,de
        ld a,(Rate)
        add a,h
        ld h,a
        ld (ShotPosY),hl
        ; Retain a partly visible 16px bullet at either edge. A projectile
        ; beyond that interval must expire before its 8.8 Y aliases row 0.
        add a,8
        cp 212+16
        jr c,ShotCheckTrigger
ShotLeftView:
        xor a
        ld (ShotTTL),a
ShotCheckTrigger:
        pop bc
        pop af
        or a
        ret z
        ld a,(ShotTTL)
        or a
        ret nz
        ld hl,(CameraWorld)
        ld e,c
        ld d,0
        add hl,de
        ld (ShotWorldX),hl
        ld h,c
        ld l,0
        ld (ShotPosX),hl
        ld a,(DriveScrollFrac)
        cpl
        ld l,a
        ld h,b
        ld (ShotPosY),hl
        ld a,17
        ld (ShotTTL),a
        call AudioShot
        call DriveHeading
        jr ShotVector

DriveHeading:
        ; Same atan quadrant and 16-way rounding as $6f7a and $d79e.
        ld hl,(DriveSpeed)
        ld a,h
        or l
        jr z,ShotStraight
        ld a,(Keys)
        and 090h
        cp 080h
        jr z,ShotAngle
        cp 010h
        jr nz,ShotStraight
ShotAngle:
        ld c,a
        ld b,5
ShotSpeedScale:
        srl h
        rr l
        djnz ShotSpeedScale
        ld a,(DriveMaxRate)
        cp 8
        ld a,24                 ; 0x180 >> 4
        jr nz,ShotNoBoost
        add a,a
ShotNoBoost:
        ld b,a
        ld a,(DriveJumpPhase)
        or a
        jr z,ShotNormalize
        srl b
ShotNormalize:
        ld a,b
        or l
        cp 16
        jr c,ShotLookup
        srl b
        srl l
        jr ShotNormalize
ShotLookup:
        ld a,b
        rlca
        rlca
        rlca
        rlca
        or l
        ld e,a
        ld d,0
        ld hl,ShotAngles
        add hl,de
        ld a,(hl)
        bit 4,c
        jr z,ShotRoundRight
        neg
        jr ShotQuantize
ShotRoundRight:
        add a,8
ShotQuantize:
        and 0f0h
        rrca
        rrca
        ret
ShotStraight:
        xor a
        ret
ShotVector:
        ld e,a
        ld d,0
        ld hl,ShotVectors
        add hl,de
        ld e,(hl)
        inc hl
        ld d,(hl)
        inc hl
        ld (ShotDX),de
        ld e,(hl)
        inc hl
        ld d,(hl)
        ld (ShotDY),de
        ret

; One-quadrant lookup of $d812 and the sixteen used headings of $d928.
; ShotVectors contains Q8.8 relative screen velocities. Screen Y grows down.
ShotAngles:
        db 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0
        db 64,32,19,13,10,8,7,6,5,5,4,4,3,3,3,3
        db 64,45,32,24,19,16,13,11,10,9,8,7,7,6,6,5
        db 64,51,40,32,26,22,19,16,15,13,12,11,10,9,9,8
        db 64,54,45,38,32,27,24,21,19,17,16,14,13,12,11,11
        db 64,56,48,42,37,32,28,25,23,21,19,17,16,15,14,13
        db 64,57,51,45,40,36,32,29,26,24,22,20,19,18,16,16
        db 64,58,53,48,43,39,35,32,29,27,25,23,22,20,19,18
        db 64,59,54,49,45,41,38,35,32,30,27,26,24,22,21,20
        db 64,59,55,51,47,43,40,37,34,32,30,28,26,25,23,22
        db 64,60,56,52,48,45,42,39,37,34,32,30,28,27,25,24
        db 64,60,57,53,50,47,44,41,38,36,34,32,30,29,27,26
        db 64,61,57,54,51,48,45,42,40,38,36,34,32,30,29,27
        db 64,61,58,55,52,49,46,44,42,39,37,35,34,32,30,29
        db 64,61,58,55,53,50,48,45,43,41,39,37,35,34,32,31
        db 64,61,59,56,53,51,48,46,44,42,40,38,37,35,33,32
ShotVectors:
        dw 0,-1024
        dw 392,-948
        dw 724,-724
        dw 948,-392
        dw 1024,0
        dw 948,392
        dw 724,724
        dw 392,948
        dw 0,1024
        dw -392,948
        dw -724,724
        dw -948,392
        dw -1024,0
        dw -948,-392
        dw -724,-724
        dw -392,-948

        include "bazooka.inc"
