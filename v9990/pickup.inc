; The ten entries at $82C00 are shared by the four equipment masks.
; IY: mask, age, fractional X, world X, fractional Y, world Y(lo,hi),
; longitudinal speed(lo,hi), signed half-pixel sideways step, rethrow flag,
; saved launch speed(lo,hi), world X high byte.
PickGear       equ 0c120h
PickShieldTime equ 0c121h        ; decimal equivalent of the original BCD counter
PickShieldTick equ 0c122h
PickCount      equ 0c123h
PickMask       equ 0c124h
PickShieldNumber equ 0c125h      ; 0=hide, 1..61 display the last native value 00..60
PickShieldShown  equ 0c126h      ; last value published to plane B
PickFlash        equ 0c127h      ; remaining chassis draws after a pickup
PickSlots      equ 0cd00h
PickSize       equ 14

PickStartStage:
        ld a,(Stage)
        or a
        jr z,PickReset
        ; At the handoff after qualification ($804E2/$804E6), equipment
        ; survives the change of course. DriveReset already set defaults.
        call PickClearSlots
        call ShotClearFlight
        ld a,(PickGear)
        bit 0,a
        jr z,PickCarryWings
        ld hl,DriveMaxRate
        ld (hl),8
PickCarryWings:
        bit 1,a
        ret z
        ld a,72
        ld (DriveJumpLimit),a
        ret

PickClearSlots:
        xor a
        ld hl,PickSlots
        ld (hl),a
        ld de,PickSlots+1
        ld bc,10*PickSize-1
        ldir
        ld (PickCount),a
        ld (PickFlash),a
        ret
PickReset:
        call PickClearSlots
PickLoseGear:
        xor a
        ld (PickFlash),a
        ld (PickGear),a
        ld (PickShieldTime),a
        ld (PickShieldTick),a
        ld (PickShieldNumber),a
        ld a,16
        ld (DriveJumpLimit),a
        ld a,6
        ld (DriveMaxRate),a
        jp ShotReset

; Called once from the common rival destruction branch. IX/HL/BC preserved.
PickDropCar:
        ld a,(CarPose)
        and 038h
        ret z
        rrca
        rrca
        rrca
        cp 5
        ret nc
        push hl
        push bc
        ld c,a
        ld b,0
        ld hl,PickBodies
        add hl,bc
        ld a,(hl)
        ld (PickMask),a
        push iy
        ld iy,PickSlots
        ld b,10
        ld de,PickSize
PickFreeSlot:
        ld a,(iy+0)
        or a
        jr z,PickInstall
        add iy,de
        djnz PickFreeSlot
        jr PickSpawnEnd
PickInstall:
        ld a,(PickMask)
        ld (iy+0),a
        ld hl,PickCount
        inc (hl)
        xor a
        ld (iy+1),a
        ld (iy+2),a
        ld (iy+4),a
        ld (iy+10),a
        ld a,(ImpactFinalX)
        add a,8
        ld e,a
        ld d,0
        ld hl,(CameraWorld)
        add hl,de
        ld (iy+3),l
        ld (iy+13),h
        ld a,e
        call PickSide
        ; Project the point of impact back to independently moving world Y.
        ld a,(ImpactCarY)
        ld e,a
        cp 228
        sbc a,a
        cpl
        ld d,a
        ld hl,207+GameShift
        or a
        sbc hl,de
        ld de,(Distance)
        add hl,de
        ld (iy+5),l
        ld (iy+6),h
        ld hl,(DriveSpeed)
        inc h
        ld (iy+7),l
        ld (iy+8),h
        ld (iy+11),l
        ld (iy+12),h
        call PickMove
PickSpawnEnd:
        pop iy
        pop bc
        pop hl
        ret

PickBodies:
        db 0,2,8,1,4         ; blue, wings, launcher, engine, shield

PickSide:
        cp 128
        ld a,0               ; 0 = +0.5 pixels/tick, FF = -0.5
        jr c,PickStoreSide
        dec a
PickStoreSide:
        ld (iy+9),a
        ret

; Called during every racing tick, including when the chassis is wrecked.
PickStep:
        ld a,(PickGear)
        bit 2,a
        jr nz,PickTickShield
        xor a                    ; $9722 clears the digits on the next update
        ld (PickShieldNumber),a
        jr PickTickDrops
PickTickShield:
        call PickShieldStep
PickTickDrops:
        ld a,(PickCount)
        or a
        ret z
        ld iy,PickSlots
        ld b,10
PickTickSlot:
        ld a,(iy+0)
        or a
        jr z,PickTickNext
        push bc
        call PickTickOne
        pop bc
PickTickNext:
        ld de,PickSize
        add iy,de
        djnz PickTickSlot
        ret

PickShieldStep:
        ld hl,PickShieldTick
        dec (hl)
        ret p
        ld (hl),60
        ld hl,PickShieldTime
        ld a,(hl)
        or a
        jr z,PickExpire
        dec (hl)
        ld (PickShieldNumber),a
        cp 7                     ; the displayed value is one less than A
        jp c,AudioShieldWarning  ; $9774: sound for 05,04,03,02,01 and 00
        ret
PickExpire:
        ld (PickShieldTick),a    ; $9754 clears both bytes, but leaves 00 on screen
        ld hl,PickGear
        res 2,(hl)
        ret

PickTickOne:
        ld a,(iy+1)
        cp 113
        jp z,PickContact
        cp 112
        jr z,PickLand
        cp 92
        jr nz,PickAdvance
        ld a,(iy+10)
        or a
        jr nz,PickLand
PickAdvance:
        call PickMove
        jp PickContact
PickLand:
        call PickPosition
        push de
        ld a,e
        add a,4               ; probe 12 px to either side, E=chassis left
        ld e,a
        call PickBlocked
        pop de
        jr nz,PickRelaunch
        push de
        ld a,e
        sub 20
        ld e,a
        call PickBlocked
        pop de
        jr nz,PickRelaunch
        push de
        ld a,e
        sub 8
        ld e,a
        ld a,d
        add a,12
        ld d,a
        call PickBlocked
        pop de
        jr nz,PickRelaunch
        push de
        ld a,e
        sub 8
        ld e,a
        ld a,d
        sub 12
        ld d,a
        call PickBlocked
        pop de
        jr nz,PickRelaunch
        ld (iy+1),113        ; fixed in world coordinates until collected
        jp PickContact
PickRelaunch:
        ld a,e
        call PickSide
        ld (iy+1),0
        ld (iy+10),1
        ld a,(iy+11)
        ld (iy+7),a
        ld a,(iy+12)
        ld (iy+8),a
        ret
PickBlocked:
        call ImpactProbe
        ld a,(ImpactMaterial)
        cp 12
        jr z,PickClearGround
        cp 8
        jr nc,PickBadGround
        ; Type 5 also checks face bit 1 on the board. Both reference
        ; courses contain no type-5 sample in the pixel masks.
PickClearGround:
        xor a
        ret
PickBadGround:
        ld a,1
        or a
        ret

PickMove:
        ; $164AA caps a flying object once it is 368 px ahead of camera.
        ld a,(iy+1)
        cp 92
        jr nc,PickMovePosition
        ld l,(iy+5)
        ld h,(iy+6)
        ld de,(Distance)
        or a
        sbc hl,de
        ld de,377
        or a
        sbc hl,de
        jp m,PickMovePosition
        ld hl,(DriveSpeed)
        ld (iy+7),l
        ld (iy+8),h
PickMovePosition:
        inc (iy+1)
        ld a,(iy+2)
        add a,128
        ld (iy+2),a
        ld a,(iy+3)
        adc a,(iy+9)
        ld (iy+3),a
        ld a,(iy+13)
        adc a,(iy+9)
        ld (iy+13),a
        ld a,(iy+4)
        add a,(iy+7)
        ld (iy+4),a
        ld a,(iy+5)
        adc a,(iy+8)
        ld (iy+5),a
        ret nc
        inc (iy+6)
        ret

; Returns the centre in E,D, signed 16-bit Y in HL and X high byte in C/A.
; Z means the centre lies inside the current horizontal camera window.
PickPosition:
        ld l,(iy+3)
        ld h,(iy+13)
        ld de,(CameraWorld)
        or a
        sbc hl,de
        ld c,h                   ; signed high byte of projected X
        ld b,l
        ld e,(iy+5)
        ld d,(iy+6)
        ld hl,(Distance)
        or a
        sbc hl,de
        ld de,223+GameShift
        add hl,de
        ld d,l
        ld e,b
        ld a,c
        or a
        ret

PickContact:
        call PickPosition
        ld a,h
        or a
        jr z,PickTestContact
        ret m                 ; flying beyond upper edge can return later
        dec a
        jr nz,PickRemove
        ld a,l
        cp 128
        ret c
        jr PickRemove
PickTestContact:
        ld a,c
        or a
        ret nz                  ; item is on a parallel stretch of road
        ld a,l
        cp 228
        ret nc
        ld a,(iy+1)
        cp 92
        ret c
        ld a,(PlayerBlast)
        ld c,a
        ld a,(DriveAirborne)
        or c
        ret nz
        ld a,(PlayerX)
        add a,8
        sub e
        add a,13
        cp 27
        ret nc
        ld a,PlayerY+18
        sub d
        cp 37
        ret nc
        ld a,(iy+0)
        call PickApply
PickRemove:
        ld (iy+0),0
        ld hl,PickCount
        dec (hl)
        ret

PickApply:
        call ScoreCarOrPickup    ; $16498 sees the collected flag, $166DE queues $0900
        call AudioPickup
        ld c,a
        ld hl,PickGear
        or (hl)
        cp (hl)                  ; $724E: only newly installed equipment flashes
        jr z,PickAlreadyOwned
        ld (hl),a
        ld a,20                  ; three four-draw pulses using the resident palette
        ld (PickFlash),a
PickAlreadyOwned:
        ld a,c
        cp 8
        jp z,ShotEquipBazooka
        cp 4
        jr z,PickShield
        cp 2
        ld a,72
        jr nz,PickMotor
        ld (DriveJumpLimit),a
        ret
PickMotor:
        ld a,8
        ld (DriveMaxRate),a
        ret
PickShield:
        ld a,(PickShieldTime)
        add a,21
        cp 62
        jr c,PickShieldSet
        ld a,61
PickShieldSet:
        ld (PickShieldTime),a
        xor a
        ld (PickShieldTick),a
        ret

; Emit only visible objects. The graphics routine accepts the native mask
; in A, centre E/D and original zoom divisor C, and advances IX past its SAT.
PickDraw:
        ld a,(PickCount)
        or a
        ret z
        ld iy,PickSlots
        ld b,10
PickDrawLoop:
        ld a,(iy+0)
        or a
        jr z,PickDrawNext
        push bc
        call PickPosition
        jr nz,PickDrawDone
        ld bc,16                  ; largest icon extends 16 pixels from centre
        add hl,bc
        ld a,h
        or a
        jr nz,PickDrawDone
        ld a,l
        cp 212+32                 ; signed Y outside -16..227
        jr nc,PickDrawDone
        ld a,(iy+1)
        ld c,a
        ld b,0
        ld hl,PickZoom
        add hl,bc
        ld c,(hl)
        ld a,(iy+0)
        push iy
        call DrawDropSprite
        pop iy
PickDrawDone:
        pop bc
PickDrawNext:
        ld de,PickSize
        add iy,de
        djnz PickDrawLoop
        ret

; $164CC/$164F2 update the velocity by +/-15 from $0400. The low byte of
; the quotient is discarded in each zoom step. $1655A adds two small bounces.
PickZoom:
        db 128,125,122,119,116,113,110,107,104,101,98,95
        db 92,89,86,83,80,77,75,73,71,69,67,65
        db 63,61,59,57,55,53,51,49,47,45,43,42
        db 41,40,39,38,37,36,35,34,33,32,31,32
        db 33,34,35,36,37,38,39,40,41,42,44,46
        db 48,50,52,54,56,58,60,62,64,66,68,70
        db 72,74,76,79,82,85,88,91,94,97,100,103
        db 106,109,112,115,118,121,124,127,128,120,112,104
        db 96,88,96,104,112,120,128,120,112,104,96,88
        db 96,104,112,120,128,128
