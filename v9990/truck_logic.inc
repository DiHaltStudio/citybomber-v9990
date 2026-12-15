        include "truck_color.inc"
TruckList: incbin "trucks.bin"

; Slot +10 is the steering goal, +13/+14 always zero (no impact impulse),
; +15 cruise speed, +17 desired speed, +19 damage countdown, +20 zero,
; +21 hit count, +22 turn distance and +24 destination lane.
TruckTick:
        ld hl,(Distance)
        ld de,(TruckTrigger)
        or a
        sbc hl,de
        call nc,TruckSpawn
        ld iy,TruckSlots
        ld a,(iy+0)
        or a
        call nz,TruckOne
        ld iy,TruckSlots+TruckSize
        ld a,(iy+0)
        or a
        ret z
        jp TruckOne
TruckSpawn:
        ld hl,(TruckNext)
        push hl
        ld de,12
        add hl,de
        ld (TruckNext),hl
        ld e,(hl)
        inc hl
        ld d,(hl)
        ld (TruckTrigger),de
        pop hl
        ld iy,TruckSlots
        ld a,(iy+0)
        or a
        jr z,TruckAllocate
        ld iy,TruckSlots+TruckSize
        ld a,(iy+0)
        or a
        ret nz
TruckAllocate:
        push hl
        push iy
        pop hl
        ld d,h
        ld e,l
        inc de
        ld (hl),0
        ld bc,TruckSize-1
        ldir
        pop hl
        inc hl
        inc hl
        ld a,(hl)
        ld (iy+5),a
        inc hl
        ld a,(hl)
        ld (iy+6),a
        inc hl
        ld a,(hl)
        ld (iy+2),a
        inc hl
        ld a,(hl)
        ld (iy+3),a
        inc hl
        ld a,(hl)
        ld (iy+15),a
        inc hl
        ld a,(hl)
        ld (iy+16),a
        inc hl
        push iy
        pop de
        push hl
        ld hl,22
        add hl,de
        ex de,hl
        pop hl
        ld bc,4
        ldir
        ld (iy+7),080h
        ld (iy+8),4
        ld (iy+17),080h
        ld (iy+18),4
        ld (iy+0),1
        ld hl,TruckCount
        inc (hl)
        ret

TruckOne:
        ld a,(iy+0)
        cp 5
        jr z,TruckWreckClock
        ld a,(iy+19)
        or a
        jr z,TruckDrive
        dec (iy+19)
TruckDrive:
        ld a,(iy+0)
        cp 4
        jr z,TruckProject
        ld e,(iy+17)
        ld d,(iy+18)
        call PursuitApproachSpeed
        ld a,(iy+9)
        ld c,(iy+10)
        cp c
        jr z,TruckMove
        sub c
        jp p,TruckTurnLeft
        ld a,(iy+9)
        add a,4
        jr TruckHeading
TruckTurnLeft:
        ld a,(iy+9)
        sub 4
TruckHeading:
        ld (iy+9),a
TruckMove:
        ld a,(iy+9)
        or a
        call nz,PursuitMove
        ld a,(iy+9)
        or a
        call z,TruckStraight
        ld a,(iy+0)
        cp 1
        call z,TruckCruise
        ld a,(iy+0)
        cp 2
        call z,TruckLane
        ld a,(iy+0)
        cp 3
        jr nz,TruckProject
        ld a,(iy+7)
        or (iy+8)
        jr nz,TruckProject
        inc (iy+0)
        jr TruckProject
TruckWreckClock:
        dec (iy+19)
        jr z,TruckGone
TruckProject:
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
        jr nc,TruckGone
        ld de,207+GameShift-352
        ex de,hl
        or a
        sbc hl,de
        ld (TruckY),hl
        ; Cull once for the 96px assembly before testing individual SAT pieces.
        ld de,80
        add hl,de
        ld de,212+96
        or a
        sbc hl,de
        ret nc
        ld l,(iy+2)
        ld h,(iy+3)
        ld de,(CameraWorld)
        or a
        sbc hl,de
        ld (TruckX),hl
        ld de,16
        add hl,de
        ld de,288
        or a
        sbc hl,de
        ret nc
        ld a,(iy+0)
        cp 5
        jr z,TruckPaint
        call TruckShots
        ld a,(iy+0)
        cp 5
        jr z,TruckPaint
        call TruckContact
        call TruckTraffic
TruckPaint:
        jp TruckDraw
TruckGone:
        ld (iy+0),0
        ld hl,TruckCount
        dec (hl)
        ret

; floor(speed * 255 / 256) at zero heading, without two 8-bit multiplies.
TruckStraight:
        ld l,(iy+7)
        ld h,(iy+8)
        ld d,0
        ld e,h
        ld a,l
        or a
        jr z,TruckStraightExact
        inc de
TruckStraightExact:
        or a
        sbc hl,de
        ld a,(iy+4)
        add a,l
        ld (iy+4),a
        ld a,(iy+5)
        adc a,h
        ld (iy+5),a
        ret nc
        inc (iy+6)
        ret
TruckCruise:
        ld a,(Frames)
        bit 6,a
        jr nz,TruckCheckTurn
        ; $103D2 uses (playerY - cabY) >> 6 in original Q24.8.
        ld hl,(Distance)
        ld bc,207+GameShift-PlayerY
        add hl,bc
        ld e,(iy+5)
        ld d,(iy+6)
        ld a,(DriveScrollFrac)
        sub (iy+4)
        sbc hl,de
        add a,a
        adc hl,hl
        add a,a
        adc hl,hl
        ld e,(iy+15)
        ld d,(iy+16)
        add hl,de
        ld (iy+17),l
        ld (iy+18),h
TruckCheckTurn:
        ld l,(iy+22)
        ld h,(iy+23)
        ld e,(iy+5)
        ld d,(iy+6)
        or a
        sbc hl,de
        jr c,TruckBeginTurn
        ret nz
        ld a,(iy+4)
        or a
        ret z
TruckBeginTurn:
        inc (iy+0)
        ret
TruckLane:
        ld l,(iy+2)
        ld h,(iy+3)
        ld e,(iy+24)
        ld d,(iy+25)
        or a
        sbc hl,de
        jr nz,TruckLaneSide
        ld a,(iy+1)
        or a
        jr z,TruckBrake
TruckLaneSide:
        ld a,8
        jr c,TruckLaneGoal
        neg
TruckLaneGoal:
        ld b,a
        ld a,(iy+10)
        or a
        jr z,TruckSetGoal
        cp b
        jr nz,TruckBrake
TruckSetGoal:
        ld (iy+10),b
        ret
TruckBrake:
        ld (iy+2),e
        ld (iy+3),d
        xor a
        ld (iy+1),a
        ld (iy+9),a
        ld (iy+10),a
        ld (iy+17),a
        ld (iy+18),a
        inc (iy+0)
        ret

; Only the cab has native collision-enable bit 0; $ED86 gives its two linked
; children $D0. $F19A accepts a new hit after 40 ticks, requiring five in total.
TruckShots:
        ld a,(iy+19)
        or a
        ret nz
        ld hl,(TruckX)
        ld a,h
        or a
        ret nz
        ld a,l
        sub 8
        ld e,a
        ld hl,(TruckY)
        ld a,h
        or a
        ret nz
        ld a,l
        cp 221
        ret nc
        sub 16
        ld d,a
        call ShotHitCar
        ret nc
        ld (iy+19),40
        inc (iy+21)
        ld a,(iy+21)
        cp 5
        ret nz
        ld (iy+0),5
        ld (iy+19),68           ; $10958: four explosion frames, 13+17+21+17
        call ScoreSpecial10k
        push ix
        push iy
        call PursuitCrashSound
        pop iy
        pop ix
        ret

TruckContact:
        ld a,(DriveAirborne)
        ld hl,PlayerBlast
        or (hl)
        ld hl,Cooldown
        or (hl)
        ld hl,PickGear
        bit 2,(hl)
        ret nz
        or a
        ret nz
        ld a,(PlayerX)
        ld l,a
        ld h,0
        ld de,8+17
        add hl,de
        ld de,(TruckX)
        or a
        sbc hl,de
        ld de,35
        or a
        sbc hl,de
        ret nc
        ld hl,(TruckY)
        ld de,-PlayerY+94
        add hl,de
        ld de,121
        or a
        sbc hl,de
        ret nc
        push ix
        push iy
        call PursuitShellDamage
        pop iy
        pop ix
        ret

TruckDraw:
        ld hl,(TruckX)
        ld de,-16
        add hl,de
        ex de,hl
        ld hl,(TruckY)
        ld bc,-17
        add hl,bc
        ld c,48
        ld b,TruckColor
        ld a,(iy+0)
        cp 5
        jr z,TruckBlastPatterns
        ld a,(iy+19)
        or a
        jr z,TruckCab
        ld c,60
        ld b,TruckFlash
TruckCab:
        call TruckDrawSection
        ld c,52
        ld b,TruckColor
        call TruckDrawSection
        ld c,56
        jp TruckDrawSection
TruckBlastPatterns:
        ld a,(iy+19)
        ld c,160
        cp 56
        jr nc,TruckBlastReady
        ld c,164
        cp 39
        jr nc,TruckBlastReady
        ld c,168
        cp 18
        jr nc,TruckBlastReady
        ld c,172
TruckBlastReady:
        ld b,040h
        call TruckDrawSection
        call TruckDrawSection
TruckDrawSection:
        ; Preserve the row's signed coordinates and advance exactly 32px.
        push bc
        call TruckDrawRow
        inc c
        inc c
        call TruckDrawRow
        pop bc
        ret
TruckDrawRow:
        push hl
        push de
        push bc
        call HeliPair
        pop bc
        pop de
        pop hl
        push de
        ld de,16
        add hl,de
        pop de
        ret

; $F258 tests six points at the nose and tail against each active type-00
; silhouette with $3B48. TreeMasks contains the same native 32x32 hit shapes.
TruckTraffic:
        push ix
        ld ix,EnemyActors
        ld b,10
TruckTrafficLoop:
        ld a,(ix+18)
        or a
        jp z,TruckNextCar
        ld a,(ix+0)
        or a
        jp z,TruckNextCar
        ld l,a
        ld h,ImpactDead/256
        bit 0,(hl)
        jr nz,TruckNextCar
        ld l,(iy+5)
        ld h,(iy+6)
        ld e,(ix+5)
        ld d,(ix+6)
        or a
        sbc hl,de              ; cab world Y minus car world Y
        ld de,32
        add hl,de
        ld a,h
        or a
        jr nz,TruckNextCar
        ld a,l
        cp 123
        jr nc,TruckNextCar
        sub 32
        ld c,a
        ld l,(ix+0)
        ld h,ImpactDx/256
        ld a,(hl)
        ld e,a
        add a,a
        sbc a,a
        ld d,a
        ld l,(ix+2)
        ld h,(ix+3)
        add hl,de
        ex de,hl
        ld l,(iy+2)
        ld h,(iy+3)
        or a
        sbc hl,de
        ld de,28
        add hl,de
        ld a,h
        or a
        jr nz,TruckNextCar
        ld a,l
        cp 56
        jr nc,TruckNextCar
        sub 28
        push bc
        call TruckProbes
        pop bc
        jr nc,TruckNextCar
        push bc
        ld a,(ix+0)
        ld (ImpactId),a
        ld l,a
        ld h,ImpactDx/256
        ld a,(ix+18)
        add a,(hl)
        ld (ImpactFinalX),a
        ld a,(ix+19)
        sub 60-GameShift
        ld (ImpactCarY),a
        ld a,(ix+13)
        or (ix+17)
        ld (CarPose),a
        push ix
        push iy
        call TreeCrashTraffic
        pop iy
        pop ix
        pop bc
TruckNextCar:
        ld de,EnemySize
        add ix,de
        dec b
        jp nz,TruckTrafficLoop
        pop ix
        ret

TruckProbes:
        ld e,a
        ld d,c
        ld hl,TruckPoints
        ld b,6
TruckProbe:
        ld a,(hl)
        inc hl
        add a,e
        ld c,a
        ld a,(hl)
        inc hl
        add a,d
        cp 32
        jr nc,TruckProbeNext
        push hl
        push bc
        ld h,a
        ld a,c
        cp 32
        jr nc,TruckProbeMiss
        ; H = native Y + 16, C = native X + 16.
        srl a
        srl a
        srl a
        ld l,a
        ld a,h
        add a,a
        add a,a
        or l
        ld l,a
        ld a,(ix+17)
        and 7
        rrca
        ld h,a
        and 128
        or l
        ld l,a
        ld a,h
        and 3
        ld h,a
        push de
        ld de,TreeMasks
        add hl,de
        ld b,(hl)
        ld a,c
        and 7
        ld e,a
        ld d,0
        ld hl,TreeMaskBits
        add hl,de
        ld a,(hl)
        and b
        pop de
        jr nz,TruckProbeHit
TruckProbeMiss:
        pop bc
        pop hl
TruckProbeNext:
        djnz TruckProbe
        or a
        ret
TruckProbeHit:
        pop bc
        pop hl
        scf
        ret
TruckPoints:
        ; $F2AE, (x+16,y+16). The last left-rear probe really repeats.
        db 4,26, 16,32, 28,26, 4,-56, 16,-58, 4,-56
