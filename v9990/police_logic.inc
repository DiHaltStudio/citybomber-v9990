; Freeway police: $140BC generates commands 50/51; $154A4 and $15510
; alternate between a flanking cell and direct pursuit. These slots alias
; the other courses' type-07 drivers. +1..6 Q16.8 X/Y, +7 speed, +9 pose,
; +10 flank, +11 steering delay, +12 attack flag, +13 kick, +15 hit tag,
; +16 hits, +17 spawn cruise (integer), +18 steering history, +20 divisor.
PoliceSlots     equ PursuitSlots
PoliceVX        equ PursuitMarks
PoliceSteer     equ PoliceVX+2
PoliceX         equ PoliceSteer+2
PoliceY         equ PoliceX+2
PoliceRow       equ PoliceY+2
PoliceColumn    equ PoliceRow+1
PoliceOldTTL    equ PoliceColumn+1
PoliceWheel      equ 0d6f0h     ; two persistent world-space tyre probes
PoliceCruiseFrac equ PoliceOldTTL+1

PoliceTick:
        ld hl,(CameraWorld)
        ld a,(PlayerX)
        add a,8
        ld e,a
        ld d,0
        add hl,de
        ld (PursuitPlayerX),hl
        ld hl,(Distance)
        ld de,80
        add hl,de
        ld (PursuitPlayerY),hl
        ; $825A4 is the signed joystick step, before impacts and camera pan.
        ld hl,0
        ld a,(Keys)
        and 090h
        jr z,PoliceInputReady
        cp 090h
        jr z,PoliceInputReady
        ld c,a
        ld hl,0180h
        ld a,(DriveMaxRate)
        cp 8
        jr nz,PoliceAirSteer
        add hl,hl
PoliceAirSteer:
        ld a,(DriveJumpPhase)
        or a
        jr z,PoliceSign
        srl h
        rr l
PoliceSign:
        bit 4,c
        call nz,PoliceNegate
PoliceInputReady:
        ld (PoliceSteer),hl
        ld iy,PoliceSlots
        ld b,0
        call PoliceCar
        ld iy,PoliceSlots+PursuitSize
        ld b,1
PoliceCar:
        ld a,(iy+0)
        dec a
        jr z,PoliceActive
        jp p,PoliceBurning
        ld hl,(Distance)
        ld de,1280
        or a
        sbc hl,de
        ret c
        ld a,(DriveSpeed+1)
        cp 3
        ret c
        ; Preserve the player's position fractions at spawn ($1412A / $14140).
        push bc
        push iy
        pop hl
        push hl
        pop de
        inc de
        ld (hl),0
        ld bc,PursuitSize-1
        ldir
        pop bc
        ld (iy+0),1
        ld (iy+10),b
        ld (iy+20),128
        ld a,(DriveXFrac)
        ld (iy+1),a
        ld a,(DriveScrollFrac)
        ld (iy+4),a
        ld hl,(DriveSpeed)
        ld (iy+7),l
        ld (iy+8),h
        ld (iy+17),h
        ld a,l
        ld hl,PoliceCruiseFrac
        ld e,b
        ld d,0
        add hl,de
        ld (hl),a
        call PoliceWheelAddress
        ld (hl),0
        inc hl
        ld (hl),0
        ld hl,(Distance)
        ld de,-48
        add hl,de
        ld (iy+5),l
        ld (iy+6),h
        ld hl,(PursuitPlayerX)
        ld de,32
        bit 0,b
        jr z,PoliceSpawnX
        ld de,-32
PoliceSpawnX:
        add hl,de
        ld (iy+2),l
        ld (iy+3),h
PoliceActive:
        call PoliceWheelAddress
        ld e,(iy+5)
        ld d,(iy+6)
        ld b,(iy+4)
        ld c,(iy+20)
        call FreewayWheelStep
        ld (iy+20),a
        ld hl,0
        ld (PoliceVX),hl
        ld c,(iy+2)
        ld b,(iy+3)
        call PursuitRoad
        cp 2
        jr nc,PoliceBend
        call PoliceChase
        jr PoliceMove
PoliceBend:
        ; $15DE4, $15E18, $15E4C: quarter, half or full forward speed
        ; across the road. Even direction codes turn left, odd codes right.
        ld c,a
        ld b,2
        ld l,(iy+7)
        ld h,(iy+8)
        cp 6
        jr nc,PoliceBendSide
        srl h
        rr l
        cp 4
        jr nc,PoliceBendSide
        dec b
        srl h
        rr l
PoliceBendSide:
        bit 0,c
        jr z,PoliceBendLeft
        ld a,b
        add a,a
        dec a
        jr PoliceBendPose
PoliceBendLeft:
        call PoliceNegate
        ld a,b
        add a,a
PoliceBendPose:
        ld (iy+9),a
        ld (PoliceVX),hl
        ; $15DEA: brake by 8 on bends until below spawn cruise minus bias.
        ld h,(iy+17)
        ld a,(PoliceCruiseFrac)
        bit 0,(iy+10)
        jr z,PoliceCruiseKnown
        ld a,(PoliceCruiseFrac+1)
PoliceCruiseKnown:
        ld l,a
        ld de,-0380h
        ld a,c
        cp 4
        jr c,PoliceBrake
        ld de,-0300h
        cp 6
        jr c,PoliceBrake
        ld de,-0280h
PoliceBrake:
        add hl,de
        ld e,(iy+7)
        ld d,(iy+8)
        or a
        sbc hl,de
        jr nc,PoliceMove
        ld hl,-8
        add hl,de
        ld (iy+7),l
        ld (iy+8),h
PoliceMove:
        ld hl,(PoliceVX)
        ld e,(iy+13)
        ld d,(iy+14)
        add hl,de
        ld c,l
        ld b,h
        push iy
        pop hl
        inc hl
        call HeliIntegrate
        inc hl
        ld c,(iy+7)
        ld b,(iy+8)
        call HeliIntegrate
        ld l,(iy+13)
        ld h,(iy+14)
        ld a,h
        or l
        jr z,PoliceScreen
        ld de,-144
        bit 7,h
        jr z,PoliceDampRight
        ld de,144
        add hl,de
        jr nc,PoliceDamped
        jr PoliceStill
PoliceDampRight:
        add hl,de
        jr c,PoliceDamped
PoliceStill:
        ld hl,0
PoliceDamped:
        ld (iy+13),l
        ld (iy+14),h
PoliceScreen:
        call PoliceProject
        ret nc
        ld de,(PursuitXY)
PoliceWeapons:
        ld a,(ShotTTL)
        ld (PoliceOldTTL),a
        call ShotHitCar
        jr nc,PoliceBodyContact
        ld (iy+15),1
        ld a,(PoliceOldTTL)
        or a
        jr z,PoliceKilled
        ld a,(ShotTTL)
        or a
        jr nz,PoliceKilled
        inc (iy+16)
        ld a,(iy+16)
        cp 2
        jr nc,PoliceKilled
        ld a,(Frames)
        rra
        ld a,4
        jr c,PoliceSetKick
        neg
PoliceSetKick:
        ld (iy+14),a
        ld (iy+13),0
        jr PoliceGround
PoliceBodyContact:
        ld de,(PursuitXY)
        call PursuitTouch
PoliceGround:
        ld l,(iy+5)
        ld h,(iy+6)
        ld c,(iy+2)
        ld b,(iy+3)
        call ActorMaterial
        cp 9
        jp c,PoliceDraw
        cp 12
        jp nc,PoliceDraw
PoliceKilled:
        ld (iy+0),2
        ld (iy+12),0
        ld (iy+21),0
        ld a,(iy+15)
        or a
        call nz,ScoreCarOrPickup
        call PursuitCrashSound
PoliceBurning:
        inc (iy+21)
        ld a,(iy+21)
        cp 64
        jr nc,PoliceRemove
        call PoliceProject
        ret nc
        ld a,(iy+21)
        ld c,160
        cp 8
        jr c,PoliceExplosion
        ld c,164
        cp 16
        jr c,PoliceExplosion
        ld c,168
        cp 32
        jr c,PoliceExplosion
        ld c,172
PoliceExplosion:
        jp PoliceDrawQuad

PoliceWheelAddress:
        ld hl,PoliceWheel
        bit 0,(iy+10)
        ret z
        inc hl
        inc hl
        ret

PoliceProject:
        ld l,(iy+5)
        ld h,(iy+6)
        ld de,(Distance)
        or a
        sbc hl,de
        ld de,128
        add hl,de
        ld a,h
        cp 2
        jr nc,PoliceRemove        ; native range [camera-128,camera+384)
        ld de,PlayerY-16+80+128
        ex de,hl
        or a
        sbc hl,de
        ld (PoliceY),hl
        ld d,l
        ld bc,28
        add hl,bc
        ld a,h
        or a
        ret nz
        ld a,l
        cp 240
        jr nc,PoliceHidden
        ld l,(iy+2)
        ld h,(iy+3)
        ld bc,(CameraWorld)
        or a
        sbc hl,bc
        ld bc,-16
        add hl,bc
        ld (PoliceX),hl
        ld bc,8
        add hl,bc
        ld a,h
        or a
        ret nz
        ld e,l
        ld (PursuitXY),de
        scf
        ret
PoliceRemove:
        ld (iy+0),0
        ld (iy+12),0
PoliceHidden:
        or a
        ret

PoliceDraw:
        ; Nearest resident size for 32 * 128 / divisor, retaining centre.
        ld a,(iy+20)
        ld c,0
        cp 148
        jr c,PolicePose
        ld c,5
        cp 198
        jr c,PolicePose
        ld c,10
PolicePose:
        ld a,(iy+9)
        add a,c
        ld e,a
        add a,a
        add a,a
        add a,176
        ld c,a
        ld a,(Frames)
        and 4
        jr z,PolicePaint
        push bc
        ld d,0
        ld h,d
        ld l,e
        add hl,hl
        add hl,de
        ld de,PoliceLampOffsets
        add hl,de
        ld c,(hl)
        inc hl
        ld b,0
        ld e,(hl)
        inc hl
        ld d,b
        ld a,(hl)
        ld hl,(PoliceY)
        dec hl
        add hl,de
        push hl
        ld hl,(PoliceX)
        add hl,bc
        ex de,hl
        pop hl
        ld c,a
        ld b,040h
        call HeliSprite
        pop bc
PolicePaint:
PoliceDrawQuad:
        call HeliQuadRoom
        jr nc,PolicePartial
        ld hl,(PoliceX)
        ld de,16
        add hl,de
        ld (VolcX),hl
        ld hl,(PoliceY)
        add hl,de
        ld (VolcY),hl
        ld b,040h
        jp EmitResidentQuad
PolicePartial:
        ld de,(PoliceX)
        ld hl,(PoliceY)
        dec hl
        ; Both X and Y remain signed words, including the partially visible
        ; halves at the upper and left edges.
        call PolicePair
        inc c
        push de
        ld de,16
        add hl,de
        pop de
PolicePair:
        ld b,040h
        call HeliSprite
        inc c
        push de
        push hl
        ld hl,16
        add hl,de
        ex de,hl
        pop hl
        ld b,040h
        call HeliSprite
        pop de
        ret

PoliceChase:
        ld hl,(PursuitPlayerY)
        ld a,(iy+12)
        or a
        jr z,PoliceFlank
        ld e,(iy+5)
        ld d,(iy+6)
        or a
        sbc hl,de
        jr nc,PoliceEndAttack    ; $154FE: passed the player, break off
        ld hl,(PursuitPlayerY)
        ld de,(PursuitPlayerX)
        jr PoliceAim
PoliceEndAttack:
        ld (iy+12),0
        ret
PoliceFlank:
        ld de,32
        add hl,de
        push hl
        ld hl,(PursuitPlayerX)
        ld de,24
        bit 0,(iy+10)
        jr z,PoliceFlankX
        ld de,-24
PoliceFlankX:
        add hl,de
        ex de,hl
        pop hl
PoliceAim:
        push de
        ld e,(iy+5)
        ld d,(iy+6)
        ld a,l
        and 0f0h
        ld l,a
        ld a,e
        and 0f0h
        ld e,a
        or a
        sbc hl,de
        call PoliceDeltaSign
        ld (PoliceRow),a
        ld hl,(PoliceSteer)
        ld a,(iy+1)
        add a,l
        ld a,h
        adc a,(iy+2)
        ld e,a
        ld a,(iy+3)
        adc a,0
        bit 7,h
        jr z,PoliceAimColumn
        dec a
PoliceAimColumn:
        ld d,a
        pop hl
        ld a,l
        and 0f8h
        ld l,a
        ld a,e
        and 0f8h
        ld e,a
        or a
        sbc hl,de
        call PoliceDeltaSign
        ld (PoliceColumn),a
        ld b,a
        ld a,(PoliceRow)
        or b
        jr nz,PoliceDwell
        ld a,(iy+12)
        or a
        jr nz,PoliceEndAttack
        ld a,(iy+10)
        or a
        ld a,(PoliceSlots+PursuitSize+12)
        jr z,PoliceOther
        ld a,(PoliceSlots+12)
PoliceOther:
        or a
        ret nz
        ld (iy+12),1
        ret
PoliceDeltaSign:
        ld a,h
        or l
        ret z
        bit 7,h
        ld a,-1
        ret nz
        ld a,1
        ret
PoliceDwell:
        ld a,b
        or a
        jr z,PoliceCompareDelay
        ld a,30
        bit 7,b
        jr z,PoliceCompareDelay
        neg
PoliceCompareDelay:
        ; Signed compare via subtraction: both endpoints are within ±30.
        sub (iy+11)
        jr z,PoliceAct
        jp m,PoliceDwellLeft
        inc (iy+11)
        ret
PoliceDwellLeft:
        dec (iy+11)
        ret
PoliceAct:
        ld a,(PoliceRow)
        or a
        call nz,PoliceSpeed
        ld a,(PoliceColumn)
        or a
        jr nz,PoliceSteering
        ld (iy+9),0
        ret
PoliceSpeed:
        ld l,(iy+7)
        ld h,(iy+8)
        ld de,(DriveSpeed)
        jp m,PoliceSlower
        ; $1565C adds 8 before comparing the two speeds.
        ld a,d
        cp 6
        jr c,PoliceCompareSpeed
        jr nz,PoliceAddEight
        ld a,e
        or a
        jr z,PoliceCompareSpeed
PoliceAddEight:
        ld bc,8
        add hl,bc
PoliceCompareSpeed:
        push hl
        ex de,hl
        or a
        sbc hl,de
        pop hl
        ld de,32
        jr nc,PoliceFaster
        ld e,4
PoliceFaster:
        add hl,de
        ld a,h
        cp 10
        jr c,PoliceSaveSpeed
        ld hl,0a00h
        jr PoliceSaveSpeed
PoliceSlower:
        push hl
        or a
        sbc hl,de
        ld de,0301h
        or a
        sbc hl,de
        pop hl
        ld de,-32
        jr c,PoliceSlowOne
        ; A negative signed difference from player speed must not double brake.
        jp m,PoliceSlowOne
        add hl,de
PoliceSlowOne:
        add hl,de
        ld a,h
        cp 4
        jr nc,PoliceSaveSpeed
        ld hl,0400h
PoliceSaveSpeed:
        ld (iy+7),l
        ld (iy+8),h
        ret

PoliceSteering:
        ld b,a
        ld l,(iy+18)
        ld h,(iy+19)
        bit 7,b
        call nz,PoliceNegate
        bit 7,h
        jr z,PoliceSteerMag
        ld hl,0
PoliceSteerMag:
        ex de,hl
        ld hl,(PoliceSteer)
        bit 7,h
        call nz,PoliceNegate
        ld a,h
        or l
        ld c,48
        jr z,PoliceSteerLimit
        ld c,64
PoliceSteerLimit:
        ld a,l
        add a,c
        ld l,a
        jr nc,PoliceSteerAcc
        inc h
PoliceSteerAcc:
        push hl                  ; maximum magnitude
        ex de,hl
        ld de,48
        ld a,c
        cp 64
        jr nz,PoliceSteerClamp
        ld e,56
PoliceSteerClamp:
        add hl,de
        pop de
        push hl
        or a
        sbc hl,de
        pop hl
        jr c,PoliceSteerApply
        ex de,hl
PoliceSteerApply:
        ld a,1
        bit 7,b
        jr z,PoliceSteerSave
        inc a
        call PoliceNegate
PoliceSteerSave:
        ld (iy+9),a
        ld (iy+18),l
        ld (iy+19),h
        ld (PoliceVX),hl
        ret

PoliceNegate:
        push af
        xor a
        sub l
        ld l,a
        sbc a,a
        sub h
        ld h,a
        pop af
        ret

        include "police_lamps.inc"
