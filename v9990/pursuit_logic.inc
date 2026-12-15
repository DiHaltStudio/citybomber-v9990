; Type $07. IY+0 active (2 on its first tick), +1..3 X, +4..6 Y,
; +7..8 forward speed, +9 heading, +10 driver, +11..12 lane destination,
; +13..14 signed sideways impact, +15 player tag, +16 driver phase,
; +17 basic shot state, +18 obstacle timer, +19 alternating action,
; +20 jump index and +21 driver attack delay.
; Both positions and both speeds retain the original eight fractional bits.
PursuitTick:
        ld a,(PursuitEnabled)
        cp 2
        jp z,PoliceTick
        call PursuitSpawn
        ld a,(PursuitSlots)
        ld hl,PursuitSlots+PursuitSize
        or (hl)
        jr z,PursuitEquipment
        ld a,(PlayerX)
        add a,8
        ld e,a
        ld d,0
        ld hl,(CameraWorld)
        add hl,de
        ld (PursuitPlayerX),hl
        ld hl,(Distance)
        ld de,207+GameShift-PlayerY
        add hl,de
        ld (PursuitPlayerY),hl
        ld iy,PursuitSlots
        call PursuitCar
        ld iy,PursuitSlots+PursuitSize
        call PursuitCar
PursuitEquipment:
        ld a,(Stage)
        cp 3
        ret nz
        ld a,(PursuitMarkCount)
        or a
        jr z,PursuitCheckShells
        ld iy,PursuitMarks
        ld b,10
PursuitMarksNext:
        push bc
        call PursuitMark
        pop bc
        ld de,5
        add iy,de
        djnz PursuitMarksNext
PursuitCheckShells:
        ld a,(PursuitShellCount)
        or a
        ret z
        ld iy,PursuitShells
        ld b,10
PursuitShellsNext:
        push bc
        call PursuitShell
        pop bc
        ld de,12
        add iy,de
        djnz PursuitShellsNext
        ret

PursuitSpawn:
        ld hl,(PursuitEvent)
        ld e,(hl)
        inc hl
        ld d,(hl)
        inc hl
        push hl
        ld hl,(Distance)
        or a
        sbc hl,de
        pop hl
        ret c
        push hl
        ld de,6
        add hl,de
        ld (PursuitEvent),hl
        pop hl
        ld iy,PursuitSlots
        ld a,(iy+0)
        or a
        jr z,PursuitAllocate
        ld iy,PursuitSlots+PursuitSize
        ld a,(iy+0)
        or a
        ret nz
PursuitAllocate:
        ld (iy+0),2
        ld a,(hl)
        inc hl
        ld (iy+5),a
        ld a,(hl)
        inc hl
        ld (iy+6),a
        ld a,(hl)
        inc hl
        ld (iy+2),a
        ld (iy+11),a
        ld a,(hl)
        inc hl
        ld (iy+3),a
        ld (iy+12),a
        ld a,(hl)
        ld (iy+10),a
        xor a
        ld (iy+1),a
        ld (iy+4),a
        ld (iy+7),a
        ld (iy+8),5
        ld (iy+9),a
        ld (iy+13),a
        ld (iy+14),a
        ld (iy+15),a
        ld (iy+16),a
        ld (iy+18),a
        ld (iy+19),a
        ld (iy+20),a
        ld (iy+21),a
        ret

PursuitCar:
        ld a,(iy+0)
        or a
        ret z
        dec a
        jr nz,PursuitFirstMove
        ld a,(iy+20)
        or a
        jr z,PursuitGroundDrive
        inc (iy+20)
        cp 33
        jr c,PursuitFirstMove
        ld (iy+20),0
        jr PursuitFirstMove
PursuitGroundDrive:
        call PursuitDrive
        call PursuitJumpCheck
PursuitFirstMove:
        ld (iy+0),1
        call PursuitMove
        ld a,(Stage)
        cp 3
        call z,PursuitCliff
        ld l,(iy+5)
        ld h,(iy+6)
        ld de,(Distance)
        or a
        sbc hl,de
        ld de,96
        add hl,de
        ld de,448
        or a
        sbc hl,de
        jp nc,PursuitRetire
        ; Here HL = relativeY-352. Project to the same top as normal cars.
        ld de,207+GameShift-352
        ex de,hl
        or a
        sbc hl,de
        ld a,l
        ld b,a
        ld de,28
        add hl,de
        ld a,h
        or a
        ret nz
        ld a,l
        cp 212+28
        ret nc
        ld l,(iy+2)
        ld h,(iy+3)
        ld de,(CameraWorld)
        or a
        sbc hl,de
        ld a,h
        or a
        ret nz
        ld a,l
        sub 8
        cp 248
        ret nc
        ld e,a
        ld d,b
        ld (PursuitXY),de
        ld a,(iy+20)
        or a
        jp nz,PursuitDraw       ; $F7EC clears the normal collision flag
PursuitWeapons:
        ld a,(ShotTTL)
        ld (iy+17),a
        call ShotHitCar
        jr nc,PursuitCarContact
        ; $8F34 gives the basic bullet $70, $8EDE gives the shell $60.
        ; $93DA sets the high bit. $FE52 treats $F0 as a normal ground
        ; probe, whereas $E0 and the shield's $D0 force material 11.
        ld (iy+15),1
        ld a,(iy+17)
        or a
        jr z,PursuitWreck
        ld a,(ShotTTL)
        or a
        jr nz,PursuitWreck
        jr PursuitTerrain
PursuitCarContact:
        call PursuitTouch
PursuitTerrain:
        ld l,(iy+5)
        ld h,(iy+6)
        ld c,(iy+2)
        ld b,(iy+3)
        call ActorMaterial
        cp 8
        jr nz,PursuitOtherTerrain
        ld a,(Stage)
        cp 3
        jr z,PursuitWreck
        jr PursuitDraw
PursuitOtherTerrain:
        cp 9
        jr c,PursuitDraw
        cp 12
        jr nc,PursuitDraw
PursuitWreck:
        ld a,(iy+15)
        or a
        call nz,ScoreSpecial2k
        call PursuitCrashSound
        ld a,(PlayerBlast)
        or a
        jr nz,PursuitRetire
        ld de,(PursuitXY)
        ld a,e
        sub 8
        ld (BlastX),a
        ld a,d
        ld (BlastY),a
        ld a,40
        ld (BlastTicks),a
PursuitRetire:
        ld (iy+0),0
        ret

PursuitDraw:
        ld a,(iy+9)
        ld c,68
        or a
        jr z,PursuitDrawBody
        ld c,72
        bit 7,a
        jr z,PursuitPoseAngle
        neg
        ld c,76
PursuitPoseAngle:
        cp 16
        jr c,PursuitDrawBody
        ld a,c
        add a,8
        ld c,a
PursuitDrawBody:
        ld de,(PursuitXY)
        ld a,(iy+20)
        or a
        jr z,PursuitPaintCar
        push de
        ld e,a
        ld d,0
        ld hl,PursuitJumpLift-1
        add hl,de
        ld a,(hl)
        pop de
        ld b,a
        ; Ground top is -28..211. Clip the jump before narrowing to the
        ; hardware Y byte so a car above -31 cannot alias the bottom edge.
        ld a,d
        add a,31
        sub b
        ret c
        sub 31
        ld d,a
PursuitPaintCar:
        ld a,040h
        jp EmitCarParts

; Some stage-four events spawn beyond the verge. Guide the car onto
; the track before projection. A shove still resolves against the actual
; ground, and jumping cars are checked only after they have landed.
PursuitCliff:
        ld a,(iy+20)
        or (iy+13)
        or (iy+14)
        ret nz
        ld h,(iy+6)
        ld a,h
        cp 063h
        ret nc
        ld l,(iy+5)
        ld b,(iy+3)
        ld c,(iy+2)
        ld e,127
        call CliffPursuit
        ret nc
        ld (iy+2),l
        ld (iy+3),h
        ld (iy+11),l
        ld (iy+12),h
        xor a
        ld (iy+1),a
        ld (iy+9),a
        ret

PursuitDrive:
        ld l,(iy+5)
        ld h,(iy+6)
        ex de,hl
        ld hl,(PursuitPlayerY)
        or a
        sbc hl,de
        ld a,(iy+10)
        cp 2
        jr z,PursuitRear
        ld b,8
        cp 4
        jr nz,PursuitPatrol
        call PursuitDropCheck
        ld de,48                ; $104E8
        add hl,de
        jr PursuitLimitDelta
PursuitPatrol:
        cp 3
        jr nz,PursuitCruise
        bit 7,h
        jr z,PursuitLimitDelta
        push hl
        ld de,64
        add hl,de
        bit 7,h
        pop hl
        jr z,PursuitLimitDelta
        ld (iy+16),1            ; $FC14 keeps the patrol at four pixels/tick
        jr PursuitHold
PursuitCruise:
        ld a,(iy+10)
        or a
        jr nz,PursuitCruiseAhead
        ld b,6                   ; $F8D0 sets $0680, the half is added below
        jr PursuitLimitDelta
PursuitCruiseAhead:
        bit 7,h
        jr z,PursuitLimitDelta
        ld b,4
        jr PursuitLimitDelta
PursuitRear:
        ld b,1                  ; $EC36 initializes the cruise bias to $0100
        bit 7,h
        jr z,PursuitRearBias
        ld b,7
PursuitRearBias:
        ld de,-48               ; $1040A uses an unclamped relative distance
        add hl,de
        jr PursuitVelocity
PursuitLimitDelta:
        ld a,(iy+16)
        or a
        jr nz,PursuitHold
        ld de,128
        add hl,de
        bit 7,h
        jr z,PursuitLimitHigh
        ld hl,0
PursuitLimitHigh:
        ld a,h
        or a
        jr z,PursuitUnbias
        ld hl,256
PursuitUnbias:
        ld de,-128
        add hl,de
PursuitVelocity:
        add hl,hl
        add hl,hl
        ld e,0
        ld a,(iy+10)
        or a
        jr nz,PursuitBaseSpeed
        ld e,128
PursuitBaseSpeed:
        ld d,b
        add hl,de
        bit 7,h
        jr z,PursuitHaveSpeed
        ld hl,0
        jr PursuitHaveSpeed
PursuitHold:
        ld hl,0400h
PursuitHaveSpeed:
        push hl
        ld a,(iy+10)
        cp 4
        call nz,PursuitLane
        ; The native ahead probe is 12..32px depending on current speed.
        ld a,(iy+8)
        cp 8
        jr c,PursuitAhead
        ld a,7
PursuitAhead:
        ld e,a
        ld d,0
        ld hl,PursuitLead
        add hl,de
        ld e,(hl)
        ld l,(iy+5)
        ld h,(iy+6)
        push hl
        add hl,de
        ld (iy+5),l
        ld (iy+6),h
        ld c,(iy+2)
        ld b,(iy+3)
        call PursuitRoad
        pop hl
        ld (iy+5),l
        ld (iy+6),h
        cp 2
        jr nc,PursuitInCurve
        ld a,(iy+10)
        cp 4
        ld a,0
        jr z,PursuitSteer
        ld l,(iy+11)
        ld h,(iy+12)
        ld e,(iy+2)
        ld d,(iy+3)
        or a
        sbc hl,de
        ld a,0
        jr z,PursuitSteer
        ld a,8
        jr nc,PursuitSteer
        ld a,-8
        jr PursuitSteer
PursuitInCurve:
        ld e,a
        ld d,0
        ld hl,PursuitHeadings
        add hl,de
        ld a,(hl)
        push af
        ld hl,PursuitCurveSpeed
        add hl,de
        ld b,(hl)
        pop af
        pop hl
        ld c,a
        ld a,h
        cp b
        jr c,PursuitCurveTarget
        ld h,b
        ld l,0
PursuitCurveTarget:
        push hl
        ld a,c
PursuitSteer:
        ld d,a
        ld a,(iy+9)
        sub d
        jr z,PursuitSpeed
        ld a,(iy+9)             ; LD preserves the signed comparison above
        jp p,PursuitSteerMinus
        add a,4
        jr PursuitSetHeading
PursuitSteerMinus:
        sub 4
PursuitSetHeading:
        ld (iy+9),a
PursuitSpeed:
        pop de
PursuitApproachSpeed:             ; DE = desired Q8.8 speed, shared with the tanker
        ld l,(iy+7)
        ld h,(iy+8)
        or a
        sbc hl,de
        jr z,PursuitStoreTarget
        jr c,PursuitAccelerate
        ld bc,-128
        add hl,bc
        jr nc,PursuitStoreTarget
        jr PursuitAddTarget
PursuitAccelerate:
        ld bc,32
        add hl,bc
        jr c,PursuitStoreTarget
PursuitAddTarget:
        add hl,de
        jr PursuitStoreSpeed
PursuitStoreTarget:
        ex de,hl
PursuitStoreSpeed:
        ld (iy+7),l
        ld (iy+8),h
        ret

; $FA28/$FB42/$FC46 select an actual lane. Fall back towards the driver
; in 16px steps when the first choice falls over a forbidden material.
PursuitLane:
        ld l,(iy+11)
        ld h,(iy+12)
        ld e,(iy+2)
        ld d,(iy+3)
        or a
        sbc hl,de
        ret nz
        ld hl,(PursuitPlayerX)
        or a
        sbc hl,de
        ld a,(iy+10)
        or a
        ld a,32
        jr z,PursuitChooseSide
        ld a,48
        ld c,(iy+10)
        dec c
        dec c
        jr nz,PursuitChooseSide
        ld a,80
PursuitChooseSide:
        ld c,a
        ld b,0
        ld de,-16
        ld a,(iy+10)
        or a
        jr nz,PursuitLaneSpacing
        ld de,-8
PursuitLaneSpacing:
        bit 7,h
        jr z,PursuitLaneSide
        ld a,c
        neg
        ld c,a
        dec b
        xor a
        sub e
        ld e,a
        ld d,0
PursuitLaneSide:
        ld hl,(PursuitPlayerX)
        add hl,bc
        ld a,l
        and 0f0h
        ld l,a
        ld b,2
        ld a,(iy+10)
        cp 2
        jr z,PursuitFourTries
        or a
        jr nz,PursuitTryLane
PursuitFourTries:
        ld b,4
PursuitTryLane:
        push bc
        push de
        push hl
        ld b,h
        ld c,l
        ld l,(iy+5)
        ld h,(iy+6)
        ld de,16
        add hl,de
        call ActorMaterial
        pop hl
        pop de
        pop bc
        cp 8
        jr c,PursuitSetLane
        cp 12
        jr z,PursuitSetLane
        add hl,de
        djnz PursuitTryLane
        ret
PursuitSetLane:
        ld (iy+11),l
        ld (iy+12),h
        ret

; $101CA uses signed products from $DF48. The nine quarter-wave pairs
; below are the exact bytes at $E2EA for headings 0,4,...32.
PursuitMove:
        ld a,(iy+9)
        bit 7,a
        jr z,PursuitAngle
        neg
PursuitAngle:
        srl a
        ld e,a
        ld d,0
        ld hl,PursuitTrig
        add hl,de
        ld a,(hl)
        inc hl
        push hl
        call PursuitComponent
        ld a,(iy+4)
        add a,l
        ld (iy+4),a
        ld a,(iy+5)
        adc a,h
        ld (iy+5),a
        jr nc,PursuitLateral
        inc (iy+6)
PursuitLateral:
        pop hl
        ld a,(hl)
        call PursuitComponent
        bit 7,(iy+9)
        jr z,PursuitDrift
        xor a
        sub l
        ld l,a
        sbc a,a
        sub h
        ld h,a
PursuitDrift:
        ld e,(iy+13)
        ld d,(iy+14)
        add hl,de
        ld a,(iy+1)
        add a,l
        ld (iy+1),a
        ld a,(iy+2)
        adc a,h
        ld (iy+2),a
        ld a,(iy+3)
        adc a,0
        bit 7,h
        jr z,PursuitStoreX
        dec a
PursuitStoreX:
        ld (iy+3),a
        ld a,(iy+20)             ; $F808 keeps the impact vector during flight
        or a
        ret nz
        ld a,d
        or e
        ret z
        ex de,hl
        bit 7,h
        ld de,-144
        jr z,PursuitDampPositive
        ld de,144
        add hl,de
        jr nc,PursuitKeepImpulse
        jr PursuitStopImpulse
PursuitDampPositive:
        add hl,de
        jr c,PursuitKeepImpulse
PursuitStopImpulse:
        ld hl,0
        ld (iy+15),0
PursuitKeepImpulse:
        ld (iy+13),l
        ld (iy+14),h
        ret

PursuitComponent:
        ld e,(iy+7)
        ld d,(iy+8)
PursuitProduct:
        ld hl,0
        ld b,8
PursuitMultiply:
        rrca
        jr nc,PursuitShift
        add hl,de
PursuitShift:
        srl h
        rr l
        djnz PursuitMultiply
        ret

PursuitTouch:
        ld a,(DriveAirborne)
        ld hl,PlayerBlast
        or (hl)
        ld hl,Cooldown
        or (hl)
        ld hl,TouchDelay
        or (hl)
        ret nz
        ld a,PlayerY-16
        sub d
        add a,13
        cp 27
        ret nc
        ld a,(PlayerX)
        sub e
        add a,11
        cp 23
        ret nc
        ld a,(PlayerX)
        cp e
        ld a,32
        ld hl,-0300h
        jr nc,PursuitShove
        neg
        ld hl,0300h
PursuitShove:
        ld (PlayerImpulse),a
        ld a,24
        ld (TouchDelay),a
        ld (iy+13),l
        ld (iy+14),h
        ld (iy+15),1
        jp PursuitBumpSound

; Driver 1 ($FA8A) jumps when the player is in a forward cone of +/-16
; angle units. Use the original angle boundaries rounded to a Q0.8 tangent.
; Far ahead, the activation only matters until the camera can see the car.
PursuitJumpCheck:
        ld a,(iy+10)
        cp 2
        ret nc
        ld a,(iy+21)
        or a
        jr z,PursuitJumpAim
        dec (iy+21)
        ret
PursuitJumpAim:
        ld l,(iy+5)
        ld h,(iy+6)
        ex de,hl
        ld hl,(PursuitPlayerY)
        or a
        sbc hl,de
        ld a,h
        or a
        ret nz
        ld a,l
        or a
        ret z
        ld (PursuitXY),hl        ; longitudinal distance before projection
        ld e,(iy+2)
        ld d,(iy+3)
        ld hl,(PursuitPlayerX)
        or a
        sbc hl,de
        ld a,(iy+9)
        add a,8
        cp 17
        ret nc                  ; road-direction control owns steep turns
        rrca
        rrca
        ld e,a
        ld d,0
        bit 7,h
        jr nz,PursuitLeftCone
        ld a,h
        or a
        ret nz
        ld a,l
        ld hl,PursuitConeRight
        jr PursuitCheckCone
PursuitLeftCone:
        ld a,h
        inc a
        ret nz
        ld a,l
        neg
        ret z
        ld hl,PursuitConeLeft
PursuitCheckCone:
        ld c,a
        ld a,(iy+10)
        or a
        ld a,c
        jr nz,PursuitConeTable
        ; The shooting driver has half the jumper's opening angle.
        push de
        ld de,PursuitConeGunLeft-PursuitConeLeft
        add hl,de
        pop de
PursuitConeTable:
        add hl,de
        ld c,a
        ld a,(hl)
        ld de,(PursuitXY)
        call PursuitProduct
        ld a,l
        cp c
        ret c
        ld (iy+21),64
        ld a,(iy+10)
        or a
        jp z,PursuitFire
        ld (iy+20),1
        ret
PursuitConeLeft:  db 171,137,106,78,51
PursuitConeRight: db 51,78,106,137,171
PursuitConeGunLeft:  db 106,78,51,25,0
PursuitConeGunRight: db 0,25,51,78,106
; The 68000 changes zoom from 128 to 94 and back using an initial vertical
; speed $0400 and gravity $0040. P1 uses fixed patterns raised by half the
; zoom difference. Index 1 is the tick that armed the jump on the 68000.
PursuitJumpLift:
        db 0,2,4,6,7,9,10,11,12,13,14,15,16,16,17,17,17
        db 17,17,17,16,16,15,14,13,12,11,10,9,7,6,4,2

; $FCC0 arms substate 1 when the driver is more than 64px ahead.
; $FCE6 runs on its next turn and then returns to substate 0. Each mark
; retains the world coordinates of the car at the instant it is released.
PursuitDropCheck:
        push hl
        push bc
        ld a,(iy+19)
        or a
        jr nz,PursuitDropTurn
        ld de,64
        add hl,de
        bit 7,h
        jr z,PursuitDropDone
        ld (iy+19),1
        jr PursuitDropDone
PursuitDropTurn:
        ld (iy+19),0
        ld a,(iy+18)
        or a
        jr nz,PursuitDropCount
        ld hl,PursuitMarks
        ld de,5
        ld b,10
PursuitFindMark:
        ld a,(hl)
        or a
        jr z,PursuitDrop
        add hl,de
        djnz PursuitFindMark
        jr PursuitReloadDrop
PursuitDrop:
        ld a,(PursuitMarkCount)
        inc a
        ld (PursuitMarkCount),a
        ld (hl),1
        inc hl
        ld a,(iy+2)
        ld (hl),a
        inc hl
        ld a,(iy+3)
        ld (hl),a
        inc hl
        ld a,(iy+5)
        ld (hl),a
        inc hl
        ld a,(iy+6)
        ld (hl),a
PursuitReloadDrop:
        ; $1CCAA adds 4, 6 or 9 for course four in successive laps.
        ; $1CBF8 adds one per occupied equipment bit; $FD58 then scales
        ; the resulting difficulty into the reload period.
        ld a,(StageLap)
        ld c,4
        or a
        jr z,PursuitAddEquipment
        ld c,6
        dec a
        jr z,PursuitAddEquipment
        ld c,9
PursuitAddEquipment:
        ld a,(PickGear)
        ld b,4
PursuitCountBits:
        rrca
        jr nc,PursuitNoBit
        inc c
PursuitNoBit:
        djnz PursuitCountBits
        ld a,c
        add a,a
        add a,a
        neg
        add a,64
        ld (iy+18),a
PursuitDropCount:
        dec (iy+18)
PursuitDropDone:
        pop bc
        pop hl
        ret

; $EF94 tests the single centre point against the native object grid.
; Its bit 1 sends the player into the same skid state as the helicopter
; crater. A mark stays where it fell while the road scrolls past it.
PursuitMark:
        ld a,(iy+0)
        or a
        ret z
        ld l,(iy+3)
        ld h,(iy+4)
        ld de,(Distance)
        or a
        sbc hl,de
        ld de,96
        add hl,de
        ld de,448
        or a
        sbc hl,de
        jp nc,PursuitRetireMark
        ld de,207+GameShift-352
        ex de,hl
        or a
        sbc hl,de
        push hl
        ld de,16
        add hl,de
        ld a,h
        or a
        pop hl
        ret nz
        ld b,l
        ld l,(iy+1)
        ld h,(iy+2)
        ld de,(CameraWorld)
        or a
        sbc hl,de
        ld a,h
        or a
        ret nz
        ld a,l
        cp 8
        ret c
        cp 248
        ret nc
        sub 8
        ld e,a
        ld d,b
        ld (PursuitXY),de
PursuitMarkContact:
        ld a,(iy+0)
        cp 1
        jr nz,PursuitPaintMark
        ld a,(DriveAirborne)
        ld hl,PlayerBlast
        or (hl)
        ld hl,Cooldown
        or (hl)
        jr nz,PursuitPaintMark
        ; Like a helicopter crater, oil affects the tyres even with saws.
        ld a,(PlayerX)
        sub e
        add a,8
        cp 17
        jr nc,PursuitPaintMark
        ld a,PlayerY
        sub d
        add a,12
        cp 25
        jr nc,PursuitPaintMark
        ld (iy+0),2
        ld a,(DriveSpin)        ; adjacent drops cannot reset the deceleration
        or a
        jr nz,PursuitPaintMark
        push ix
        push iy
        call HeliDamage
        pop iy
        pop ix
PursuitPaintMark:
        ld de,(PursuitXY)
        ld a,d
        sub 16
        ld d,a
        ld c,48
        ld a,040h
        jp EmitCarParts

; $FDD4 creates a type-05 projectile pointed along the car's heading.
; Its forward speed is the player's speed times cosine plus $0200 and its
; lateral speed uses the sine. These are fixed on the firing tick.
PursuitFire:
        push iy
        ld hl,PursuitShells
        ld de,12
        ld b,10
PursuitFindShell:
        ld a,(hl)
        or a
        jr z,PursuitMakeShell
        add hl,de
        djnz PursuitFindShell
        pop iy
        ret
PursuitMakeShell:
        ld a,(PursuitShellCount)
        inc a
        ld (PursuitShellCount),a
        ld (hl),1
        inc hl
        push iy
        pop de
        inc de
        ld b,6
PursuitShellCoords:
        ld a,(de)
        ld (hl),a
        inc de
        inc hl
        djnz PursuitShellCoords
        push hl
        ld a,(iy+9)
        bit 7,a
        jr z,PursuitShellAngle
        neg
PursuitShellAngle:
        srl a
        ld e,a
        ld d,0
        ld hl,PursuitTrig
        add hl,de
        ld a,(hl)
        inc hl
        push hl
        ld de,(DriveSpeed)
        call PursuitProduct
        ld de,0200h
        add hl,de
        ex de,hl
        pop hl
        ld a,(hl)
        push de
        ld de,(DriveSpeed)
        call PursuitProduct
        bit 7,(iy+9)
        jr z,PursuitShellHeading
        xor a
        sub l
        ld l,a
        sbc a,a
        sub h
        ld h,a
PursuitShellHeading:
        pop de
        ld b,h
        ld c,l
        pop hl
        ld (hl),c
        inc hl
        ld (hl),b
        inc hl
        ld (hl),e
        inc hl
        ld (hl),d
        inc hl
        ld (hl),0
        pop iy
        jp PursuitGunSound

; +1..3 and +4..6 are Q16.8 world coordinates. $F500 moves both axes,
; then the ballistic zoom descends towards its minimum 24 and returns to
; 128. $F57E leaves the explosion fixed in world space when it lands.
PursuitShell:
        ld a,(iy+0)
        or a
        ret z
        cp 84
        jp nc,PursuitRetireShell
        inc (iy+0)
        cp 64
        jr nc,PursuitShellProject
        ld a,(iy+1)
        add a,(iy+7)
        ld (iy+1),a
        ld a,(iy+2)
        adc a,(iy+8)
        ld (iy+2),a
        ld a,(iy+3)
        adc a,0
        bit 7,(iy+8)
        jr z,PursuitShellKeepX
        dec a
PursuitShellKeepX:
        ld (iy+3),a
        ld a,(iy+4)
        add a,(iy+9)
        ld (iy+4),a
        ld a,(iy+5)
        adc a,(iy+10)
        ld (iy+5),a
        jr nc,PursuitShellProject
        inc (iy+6)
PursuitShellProject:
        ld l,(iy+5)
        ld h,(iy+6)
        ld de,(Distance)
        or a
        sbc hl,de
        ld de,96
        add hl,de
        ld de,448
        or a
        sbc hl,de
        jp nc,PursuitRetireShell
        ld de,207+GameShift-352
        ex de,hl
        or a
        sbc hl,de
        ld a,h
        or a
        ret nz
        ld a,l
        cp 212
        ret nc
        ld b,l
        ld l,(iy+2)
        ld h,(iy+3)
        ld de,(CameraWorld)
        or a
        sbc hl,de
        ld a,h
        or a
        ret nz
        ld e,l
        ld d,b
        ld (PursuitXY),de
        ld a,(iy+0)
        cp 64
        jr nc,PursuitShellBlast
        ld hl,PursuitSmallRound
        ld b,1
        cp 5
        jr c,PursuitPaintRound
        cp 61
        jr nc,PursuitPaintRound
        ld b,4
        ld hl,PursuitMidRound
        cp 13
        jr c,PursuitPaintRound
        cp 52
        jr nc,PursuitPaintRound
        ld hl,PursuitLargeRound
PursuitPaintRound:
        call WeaponHasRoom
        ret nc
        jp WeaponArtPart
PursuitShellBlast:
        bit 7,(iy+11)
        jr nz,PursuitShellFlare
        ld a,(DriveAirborne)
        ld hl,PlayerBlast
        or (hl)
        ld hl,Cooldown
        or (hl)
        jr nz,PursuitShellFlare
        ld a,(PickGear)
        bit 2,a
        jr nz,PursuitShellFlare
        ld a,(PlayerX)
        add a,8
        sub e
        add a,8
        cp 17
        jr nc,PursuitShellFlare
        ld a,PlayerY
        sub d
        add a,12
        cp 25
        jr nc,PursuitShellFlare
        set 7,(iy+11)
        push ix
        push iy
        call PursuitShellDamage
        pop iy
        pop ix
PursuitShellFlare:
        ld a,(iy+0)
        sub 64
        cp 18
        ret nc
        ld c,128
        ld de,(PursuitXY)
        cp 5
        ld a,WeaponPoseBlast0
        jp c,PursuitDrawShellFlare
        ld a,(iy+0)
        cp 75
        ld a,WeaponPoseBlast1
        jp c,PursuitDrawShellFlare
        ld a,WeaponPoseBlast2
        jp PursuitDrawShellFlare

PursuitSmallRound: db -9,52,-8
PursuitMidRound:   db -13,53,-12,-13,54,4,3,55,-12,3,56,4
PursuitLargeRound: db -17,57,-16,-17,58,0,-1,59,-16,-1,60,0

PursuitTrig:      db 255,0,254,25,250,50,244,74,236,98,225,120,212,142,197,162,180,180
PursuitLead:      db 12,12,16,16,20,24,28,32
PursuitHeadings:  db 0,0,-8,8,-20,20,-32,32
PursuitCurveSpeed: db 8,8,7,7,5,5,3,3
PursuitList2:     incbin "actor07-fase2.bin"
PursuitList4:     incbin "actor07-fase4.bin"

PursuitRetireMark:
        ld hl,PursuitMarkCount
        dec (hl)
        jp PursuitRetire
PursuitRetireShell:
        ld hl,PursuitShellCount
        dec (hl)
        jp PursuitRetire

        include "police_logic.inc"
