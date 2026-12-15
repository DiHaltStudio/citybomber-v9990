; Type 16 traffic, City Bomber World. A0 offsets in comments refer to main.s.
; 10 actors as at $13FD0. Positions and velocities have 8 fraction bits.
EnemyActors equ 0cb00h
EnemySize   equ 24
EnemyNext   equ 0cbf0h
EnemyId     equ 0cbf2h
EnemyPage   equ 0cbf3h
EnemySideDelta equ 0cbf4h       ; +$20, accumulated signed Q8.8 for the active actor
EnemyPrevious equ 0cbf6h
EnemyWriting  equ 0cbf8h
EnemyRoadCell equ 0cbfah
EnemyProjectionY equ 0cbfdh      ; Distance + 267, shared by every live car
EnemyListA    equ 0cc00h
EnemyListB    equ 0cc40h
; IX record: id, lateral 24b, longitudinal 24b, speed 16b, cruise speed 16b,
; script pointer, body, lane ticks (signed), step (0.5 / 1), speed order,
; visual tilt, previous on-screen X and biased Y, centre direction, corner carry direction,
; Q8.8 lateral distance remaining in the corner carry.
EnemyReset:
        xor a
        ld hl,EnemyActors
        ld (hl),a
        ld de,EnemyActors+1
        ld bc,EnemyWriting+2-EnemyActors-1
        ldir
        ld hl,EnemyListA         ; B is terminated before its first read
        ld (hl),a
        ld (EnemyPrevious),hl
        ld hl,08000h
        ; $B976 XORs the player's score byte $80484 with $8074A. The
        ; World set initializes $8074A to BCD $50 (bit zero clear).
        ld a,(ScoreTotal+2)
        rra
        jr nc,EnemyListSelected
        ld hl,0b800h
EnemyListSelected:
        ld (EnemyNext),hl
        ld a,(CourseEnemy)
        ld (EnemyPage),a
        ret

EnemyStep:
        ld a,(EnemyPage)
        ld (BankReg),a
EnemySpawn:
        ld hl,(EnemyNext)
        ld e,(hl)
        inc hl
        ld d,(hl)
        inc hl
        push hl
        ld hl,(Distance)
        or a
        sbc hl,de
        pop hl
        jp c,EnemyTickAll
        ld ix,EnemyActors
        ld de,EnemySize
        ld b,10
EnemyFree:
        ld a,(ix+0)
        or a
        jr z,EnemyInstall
        add ix,de
        djnz EnemyFree
        ; The original skips an entry if all ten actor slots are occupied.
        ld de,9
        add hl,de
        ld (EnemyNext),hl
        jr EnemySpawn
EnemyInstall:
        ld a,(EnemyId)
        inc a
        ld (EnemyId),a
        ld (ix+0),a
        ld a,(hl)
        ld (ix+5),a
        inc hl
        ld a,(hl)
        ld (ix+6),a
        inc hl
        ld a,(hl)
        ld (ix+2),a
        inc hl
        ld a,(hl)
        ld (ix+3),a
        inc hl
        ld a,(Stage)
        cp 2
        jr nz,EnemyInstallSpeed
        ; $1404E places a car relative to the current 256-pixel tunnel page.
        ld a,(CameraWorld)
        ld e,a
        ld a,(ix+2)
        sub e
        ld a,(CameraWorld+1)
        adc a,0
        ld (ix+3),a
EnemyInstallSpeed:
        ld a,(hl)
        ld (ix+7),a
        ld (ix+9),a
        inc hl
        ld a,(hl)
        ld (ix+8),a
        ld (ix+10),a
        inc hl
        ld a,(hl)
        ld (ix+11),a
        inc hl
        ld a,(hl)
        ld (ix+12),a
        inc hl
        ld a,(hl)
        ld (ix+13),a
        inc hl
        ld (EnemyNext),hl
        xor a
        ld (ix+1),a
        ld (ix+4),a
        ld (ix+14),a
        ld (ix+16),a
        ld (ix+17),a
        ld (ix+18),a
        ld (ix+20),a
        ld (ix+21),a
        jp EnemySpawn

EnemyTickAll:
        ld hl,(Distance)
        ld de,267
        add hl,de
        ld (EnemyProjectionY),hl
        ld hl,(EnemyPrevious)
        ld a,l
        xor 040h
        ld l,a
        ld (EnemyWriting),hl
        ; Both arrays fit within their own 256-byte pages. Use ordinary
        ; pointers for the ten-slot scan; only live actors need IX and IY.
        ld hl,EnemyActors
        ld de,CarList
        ld bc,10*256+4
EnemySlot:
        ld a,(hl)
        or a
        jr z,EnemyEmptySlot
        push hl
        pop ix
        push de
        pop iy
        exx                     ; preserve the scanning pointers and counter
        ld l,a
        ld h,ImpactDead/256
        bit 0,(hl)
        jr nz,EnemyRemove
        call EnemyFollow
        call EnemyTerrain
        cp 4                    ; lava consumed this slot before movement
        jr z,EnemySlotDone
        ; On a straight with the same preceding direction, Road and
        ; CornerStep do no lateral work. A queued corner still runs.
        ld hl,0
        ld (EnemySideDelta),hl
        ld (ix+17),l
        ld c,a                  ; tyre response
        ld a,(EnemyRoadCell)
        and 7
        or (ix+20)
        or (ix+21)
        jr nz,EnemyTurn
        ld a,c
        or a
        call nz,EnemySurfaceBrake
        jr EnemyDrive
EnemyTurn:
        push bc
        call EnemyRoad
        pop bc
        ld a,c
        call EnemySurfaceBrake
        call EnemyCornerStep
EnemyDrive:
        ld a,(Stage)
        cp 2
        call z,FreewayTrafficTick
        ld a,(ix+12)
        or a
        call nz,EnemyOrders
        call EnemyAdvance
        call EnemyProject
EnemySlotDone:
        exx
        jr EnemyNextSlot
EnemyRemove:
        exx
        xor a
        ld (hl),a
EnemyEmptySlot:
        ld (de),a
EnemyNextSlot:
        ld a,e
        add a,c
        ld e,a
        ld a,l
        add a,EnemySize
        ld l,a
        djnz EnemySlot
        ld hl,(EnemyWriting)
        ld (hl),0
        ld hl,EnemyPrevious      ; both lists share the same high byte
        ld a,(hl)
        xor 040h
        ld (hl),a
        ret

; $15760/$15872. The arcade tests its previous screen collision buffer,
; alternating the tick for each object. Store only visible records to scan.
EnemyFollow:
        ld a,(Frames)
        xor (ix+0)
        and 1
        ret z
        ld a,(ix+14)
        or a
        ret nz
        ld a,(ix+18)
        or a
        ret z
        ld c,a
        ld d,(ix+19)
        ld hl,(EnemyPrevious)
EnemyLook:
        ld a,(hl)
        or a
        ret z
        inc hl
        sub c
        add a,9
        cp 19
        jr nc,EnemyLookNext
        ld a,d
        sub (hl)
        jr c,EnemyLookNext
        sub 20
        cp 25
        jr c,EnemyFoundLeader
EnemyLookNext:
        inc hl
        inc hl
        inc hl
        jr EnemyLook
EnemyFoundLeader:
        inc hl
        ld e,(hl)
        inc hl
        ld d,(hl)
        ld l,(ix+7)
        ld h,(ix+8)
        or a
        sbc hl,de
        ret c
        ld a,l
        or h
        ret z
        ld a,h
        cp 9
        jr c,EnemyBrakeIndex
        ld a,8
EnemyBrakeIndex:
        add a,5
        ld l,a
        ld h,0
        add hl,hl
        add hl,hl
        add hl,hl
        add hl,hl
        add hl,hl
        ex de,hl
        ld l,(ix+7)
        ld h,(ix+8)
        or a
        sbc hl,de
        jr nc,EnemyStoreSpeed
        ld hl,0
EnemyStoreSpeed:
        ld (ix+7),l
        ld (ix+8),h
        ret

; Read both terrain properties with one lookup. A homogeneous 8x8 cell
; covers all four directions of tilt and both front wheels, including the
; extreme subpixel positions next to a metatile boundary.
EnemyTerrain:
        ld c,(ix+2)
        ld b,(ix+3)
        ; Each interval covers all 256 longitudinal pixels and all wheel
        ; offsets. Curves, mixed materials and the repeating freeway fall
        ; back to the full lookup. Follow and lane orders still run.
        ld a,(Stage)
        cp 2
        jr z,EnemyReadCell
        ld a,b
        cp 3
        jr nc,EnemyReadCell
        add a,a
        add a,094h
        ld h,a
        ld l,(ix+6)
        ld a,c
        cp (hl)
        jr c,EnemyReadCell
        inc h
        ld a,(hl)
        cp c
        jr c,EnemyReadCell
        xor a
        ld (EnemyRoadCell),a
        ret
EnemyReadCell:
        call EnemyWorldCell
        ld (EnemyRoadCell),a
        and 018h
        ret z
        cp 018h
        jp z,EnemyTyres
        ; Road friction only applies in the native camera strip (17..240).
        ld e,a
        ld l,(ix+2)
        ld h,(ix+3)
        ld bc,(CameraWorld)
        or a
        sbc hl,bc
        ld a,h
        or a
        jp nz,EnemyNoTyres
        ld a,l
        sub 24
        cp 210
        jp nc,EnemyTyres
        ld a,e
        rrca
        rrca
        rrca
        ret

; BC = unsigned transverse world coordinate. The two directory bytes
; select a 256-byte pattern of eight tile rows by 32 columns. Return
; the entire road byte in A and leave the traffic command bank mapped.
EnemyWorldCell:
        ld a,(Stage)
        cp 2
        jr nz,EnemyAcrossCourse
        ld b,0                   ; the tunnel repeats every 256 pixels
EnemyAcrossCourse:
        ld a,b
        cp 3
        jr nc,EnemyOffMap
EnemyCellInRange:
        add a,a
        add a,a
        add a,088h
        ld d,a                   ; $8800, $8C00 or $9000
        ld a,(ix+6)
        rlca
        rlca
        ld l,a
        and 3
        add a,d
        ld h,a
        ld a,l
        and 0fch
        ld l,a
        ld a,(ix+5)
        rlca
        rlca
        ld e,a
        and 3
        or l
        ld l,a
        ld d,(hl)                ; bank offset from EnemyPage
        set 5,h
        ld h,(hl)                ; precomputed $80..$BF page within that bank
        ld a,(EnemyPage)
        ld b,a
        add a,d
        ld (BankReg),a
        ld a,c
        rrca
        rrca
        rrca
        and 31
        ld l,a
        ld a,e
        and 0e0h
        or l
        ld l,a
        ld c,(hl)
        ld a,b
        ld (BankReg),a
        ld a,c
        ret
EnemyOffMap:
        ; From the first tile outside either boundary the opposite wheel
        ; can still touch column 0 or 95. Further out both probes see void.
        cp 3
        jr z,EnemyBeyondRight
        inc a
        jr nz,EnemyVoid
        ld a,c
        cp 248
        jr c,EnemyVoid
        ld c,0
        xor a
        call EnemyCellInRange
        and 7
        ret z
        ld a,040h
        ret
EnemyBeyondRight:
        ld a,c
        cp 8
        jr nc,EnemyVoid
        ld c,255
        ld a,2
        call EnemyCellInRange
        and 7
        ret z
        ld a,020h
        ret
EnemyVoid:
        xor a
        ret

; $15E7C samples the two front tyres. Previous tilt selects points from
; $99F2, including the independent +/-2 px offsets in the 68000 code.
; Only count tyres inside the lateral strip the arcade has populated.
; All positions here are native world coordinates, even on a stationary turn.
EnemyTyres:
        ld l,(ix+2)
        ld h,(ix+3)
        ld de,(CameraWorld)
        or a
        sbc hl,de
        ld a,h
        or a
        jp nz,EnemyNoTyres
        ld b,l
        ld a,(ix+17)
        add a,a
        add a,a
        ld l,a
        ld h,0
        ld de,EnemyTyreOffsets
        add hl,de
        push hl
        ld c,(hl)
        inc hl
        ld l,(hl)
        push bc
        call EnemyTyre
        pop bc
        pop hl
        inc hl
        inc hl
        ld c,(hl)
        inc hl
        ld l,(hl)
        push af
        call EnemyTyre
        pop de
        ; Material priority at $1622E places 2 above 1, then road 0.
        ; More severe reactions outrank both. Keep the stronger response.
        cp d
        jr nc,EnemyTyresDone
        ld a,d
EnemyTyresDone:
        cp 4
        jr nz,EnemyTyresRestore
        call HeliRestoreBank
        call VolcTrafficLava
EnemyTyresRestore:
        ld e,a
        ld a,(EnemyPage)
        ld (BankReg),a
        ld a,e
        ret
EnemyNoTyres:
        xor a
        ret

; B=local centre X, C=signed wheel offset X, L=signed world Y offset.
; Look up the material under the wheel using its complete world position.
EnemyTyre:
        ld a,b
        add a,c
        sub 17
        cp 224
        jp nc,EnemyNoTyres
        ld a,l
        add a,a
        sbc a,a
        ld h,a
        ld e,(ix+5)
        ld d,(ix+6)
        add hl,de
        push hl
        ld a,c
        add a,a
        sbc a,a
        ld b,a
        ld l,(ix+2)
        ld h,(ix+3)
        add hl,bc
        ld b,h
        ld c,l
        pop hl
        call WorldMaterial
        ld l,a
        ld h,0
        ld de,EnemyTyreMaterial
        add hl,de
        ld a,(hl)
        ret
; Index by the tilt encoding used in the resident 32x32 opponent patterns.
EnemyTyreOffsets:
        db -4,8,3,8, -3,8,4,8, 0,9,6,3, 3,9,7,1
        db -4,8,3,8, -4,8,3,8, -6,3,0,9, -7,1,-3,9
EnemyTyreMaterial:
        db 0,1,2,3,3,0,0,0,3,3,4,0,0,0,0,0

EnemySurfaceBrake:
        dec a
        cp 2
        ret nc
        ; $15FF6/$16022, prior to the normal $08/tick cruise recovery.
        inc a
        ld d,a                   ; 1 or 2 px/tick below cruise
        ld e,0
        ld l,(ix+9)
        ld h,(ix+10)
        or a
        sbc hl,de
        ld c,d
        ld e,(ix+7)
        ld d,(ix+8)
        or a
        sbc hl,de
        ret nc
        ex de,hl
        ld a,c
        rrca
        rrca
        ld e,a                   ; $40 or $80 speed units
        ld d,0
        or a
        sbc hl,de
        jp EnemyStoreSpeed

; $15CF8. On entering/leaving a sloping tile, the board probes 800
; Q8.8 units either side of the centre. The common straight path uses the
; centre byte already read for the tyres. The curve affects world X independently of camera X.
EnemyRoad:
        ld a,(EnemyRoadCell)
        and 7
        cp (ix+20)
        jp z,EnemyCurveFull
        ld c,a
        ; The probes are only 6.25 px apart. They can cross at most one
        ; 8px tile edge, and most neighbours are in the same metatile.
        ld a,(ix+2)
        and 7
        cp 3
        jr c,EnemyProbeLeft
        jr nz,EnemyTestRight
        ld a,(ix+1)
        cp 32
        jr c,EnemyProbeLeft
        jr EnemyBoundary
EnemyTestRight:
        cp 5
        jr nc,EnemyProbeRight
        ld a,(ix+1)
        cp 224
        jr c,EnemyBoundary
EnemyProbeRight:
        ld a,(EnemyRoadCell)
        bit 6,a
        jr z,EnemyBoundary
        jr EnemySplitRoad
EnemyProbeLeft:
        ld a,(EnemyRoadCell)
        bit 5,a
        jr z,EnemyBoundary
EnemySplitRoad:
        ; The road changes across the width of the car. At $15D5A the
        ; old turn becomes an order ($148EA..$14942) spanning this corner.
        ld a,(ix+20)
        ld (ix+21),a
        ld e,(ix+1)
        ld a,(ix+2)
        and 7
        ld d,a
        bit 0,(ix+20)
        jr nz,EnemyCornerRight
        ld hl,0800h
        add hl,de
        jr EnemyCornerLength
EnemyCornerRight:
        ld hl,1000h
        or a
        sbc hl,de
EnemyCornerLength:
        ld (ix+22),l
        ld (ix+23),h
        ld (ix+20),c
        ret
EnemyBoundary:
        ; $15D8E splits this tick between the new and previous headings
        ; by the longitudinal fraction already inside the 8-pixel tile.
        ld a,(ix+20)
        ld (ix+20),c
        push af
        ld a,(ix+5)
        and 7
        ld h,a
        ld l,(ix+4)
        ld e,(ix+7)
        ld d,(ix+8)
        ex de,hl
        or a
        sbc hl,de
        push hl
        ex de,hl
        call EnemyCurveApply
        pop hl
        pop af
        ld c,a
        jp EnemyCurveApply
EnemyCurveFull:
        ld c,a
        ld l,(ix+7)
        ld h,(ix+8)
        jp EnemyCurveApply

; The queued corner order runs after the two tyres have adjusted speed.
EnemyCornerStep:
        ld a,(ix+21)
        cp 2
        ret c
        ld c,a
        ld l,(ix+7)
        ld h,(ix+8)
        call EnemyCurveScale
        ex de,hl
        ld l,(ix+22)
        ld h,(ix+23)
        or a
        sbc hl,de
        jr nc,EnemyCornerStore
        add hl,de
        ex de,hl                 ; final step uses just the remaining distance
        ld hl,0
EnemyCornerStore:
        ld (ix+22),l
        ld (ix+23),h
        ld a,h
        or l
        jr nz,EnemyCornerMove
        ld (ix+21),a
EnemyCornerMove:
        ex de,hl
        jr EnemyApplyLateral

EnemyCurveApply:
        ld a,c
        cp 2
        ret c
        call EnemyCurveScale
        push de
        call EnemyApplyLateral
        pop de
        ld l,(ix+9)
        ld h,(ix+10)
        or a
        sbc hl,de
        ld e,(ix+7)
        ld d,(ix+8)
        or a
        sbc hl,de
        ret nc
        ex de,hl
        ld de,8
        or a
        sbc hl,de
        jp EnemyStoreSpeed

EnemyCurveScale:
        ld de,0280h
        cp 6
        ret nc
        ld de,0300h
        srl h
        rr l
        cp 4
        ret nc
        ld de,0380h
        srl h
        rr l
        ret

EnemyApplyLateral:
        bit 0,c
        jr nz,EnemyRoadRight
        xor a
        sub l
        ld l,a
        sbc a,a
        sub h
        ld h,a
EnemyRoadRight:
        ld a,c
        srl a
        bit 0,c
        jr nz,EnemyRoadPose
        or 4
EnemyRoadPose:
        ld (ix+17),a
        ld de,(EnemySideDelta)
        add hl,de
        ld (EnemySideDelta),hl
        ret

; $147AE: execute commands once their world position is reached.
EnemyOrders:
        ld l,(ix+11)
        ld h,(ix+12)
        ld a,(hl)
        inc hl
        and (hl)
        inc a
        jr nz,EnemyNextOrder
        ld (ix+12),0
        ret
EnemyNextOrder:
        dec hl
        ld e,(hl)
        inc hl
        ld d,(hl)
        inc hl
        push hl
        ld l,(ix+5)
        ld h,(ix+6)
        or a
        sbc hl,de
        pop hl
        ret c
        ld a,(hl)
        inc hl
        ld (ix+11),l
        ld (ix+12),h
        cp 33
        jr nz,EnemyLaneOrder
        ld (ix+16),a
        jr EnemyOrders
EnemyLaneOrder:
        ; $14F82/$152B2: six cars take a 32-pixel right turn in the lava course.
        cp 38
        jr nz,EnemyRegularLane
        ld (ix+14),32
        ld (ix+15),3
        jr EnemyOrders
EnemyRegularLane:
        ; 30/31: move +/-1 px for 64 ticks. 16: +0.5 px for 64 ticks.
        ld (ix+15),2
        cp 16
        jr nz,EnemyFullStep
        ld (ix+15),1
EnemyFullStep:
        cp 31
        ld a,64
        jr nz,EnemySetLane
        neg
EnemySetLane:
        ld (ix+14),a
        jr EnemyOrders

EnemyAdvance:
        ld a,(ix+14)
        or a
        jp z,EnemyStraight
        ld de,0100h
        ld c,1
        bit 7,a
        jr z,EnemyRight
        inc (ix+14)
        ld de,0ff00h
        ld c,5
        jr EnemyLateral
EnemyRight:
        dec (ix+14)
        ld a,(ix+15)
        cp 1
        jr nz,EnemyLateral
        ld de,0080h
EnemyLateral:
        ld hl,(EnemySideDelta)
        add hl,de
        ld (EnemySideDelta),hl
EnemyLateralTilt:
        ld (ix+17),c
        ; $14ED6/$14EF8 cut $10 while faster than cruise minus $180.
        ld a,(ix+15)
        cp 2
        jr nz,EnemyCruiseOrder
        ld l,(ix+9)
        ld h,(ix+10)
        ld de,0180h
        or a
        sbc hl,de
        ld e,(ix+7)
        ld d,(ix+8)
        or a
        sbc hl,de
        jr nc,EnemyCruiseOrder
        ex de,hl
        ld de,16
        or a
        sbc hl,de
        call EnemyStoreSpeed
        jr EnemyCruiseOrder
EnemyStraight:
        ld a,(ix+16)
        or a
        jr nz,EnemyCruiseOrder
        ld l,(ix+7)
        ld h,(ix+8)
        ld a,h
        cp (ix+10)
        jr c,EnemyCruiseRaise
        jr nz,EnemyCap
        ld a,l
        cp (ix+9)
        jr z,EnemyTravel
        jr nc,EnemyCap
EnemyCruiseRaise:
        ld de,8
        add hl,de
        jr EnemyCap
EnemyCruiseOrder:
        ; $14F32/$1533E: opcode 33 ramps to 0300 at +/-0010 per tick.
        ld a,(ix+16)
        or a
        jr z,EnemyRecover
        ld l,(ix+7)
        ld h,(ix+8)
        ld de,0300h
        or a
        sbc hl,de
        jr z,EnemySpeedReached
        bit 7,h
        jr nz,EnemyRaiseSpeed
        ld de,16
        or a
        sbc hl,de
        jr c,EnemySpeedReached
        jr z,EnemySpeedReached
        jr EnemySpeedDelta
EnemyRaiseSpeed:
        ld de,16
        add hl,de
        jr c,EnemySpeedReached
EnemySpeedDelta:
        ld de,0300h
        add hl,de
        call EnemyStoreSpeed
        jr EnemyRecover
EnemySpeedReached:
        ld (ix+16),0
        ld hl,0300h
        call EnemyStoreSpeed
EnemyRecover:
        ; $143E6 adds 8 towards the cruise speed and caps at ten px/tick.
        ld l,(ix+7)
        ld h,(ix+8)
        ld e,(ix+9)
        ld d,(ix+10)
        or a
        sbc hl,de
        ld l,(ix+7)
        ld h,(ix+8)
        jr nc,EnemyCap
        ld de,8
        add hl,de
EnemyCap:
        ld a,h
        cp 10
        jr c,EnemyMove
        ld hl,0a00h
EnemyMove:
        call EnemyStoreSpeed
EnemyTravel:
        ld de,(EnemySideDelta)
        ld a,d
        or e
        call nz,EnemyCommitSteering
        ld a,(ix+4)
        add a,l
        ld (ix+4),a
        ld a,(ix+5)
        adc a,h
        ld (ix+5),a
        ret nc
        inc (ix+6)
        ret

; $14488 limits the sum of road, corner carry and lane command to +/-10px.
; This also protects a car moving laterally across a tile boundary while its
; longitudinal fractional distance exceeds the current speed.
EnemyCommitSteering:
        push hl                 ; caller keeps speed for longitudinal integration
        ex de,hl
        bit 7,h
        jr z,EnemyLimitRight
        ld a,h
        cp 0f6h
        jr nc,EnemyCommitX
        ld hl,-2560
        jr EnemyCommitX
EnemyLimitRight:
        ld a,h
        cp 10
        jr c,EnemyCommitX
        ld hl,2560
EnemyCommitX:
        ld a,h
        add a,a
        sbc a,a
        ld b,a
        ld a,(ix+1)
        add a,l
        ld (ix+1),a
        ld a,(ix+2)
        adc a,h
        ld (ix+2),a
        ld a,(ix+3)
        adc a,b
        ld (ix+3),a
        pop hl
        ret

EnemyProject:
        ; Encoded Y = Distance + 267 - world Y. The native lifetime
        ; includes encoded values -116..395; only 0..255 reach CarList.
        ld hl,(EnemyProjectionY)
        ld e,(ix+5)
        ld d,(ix+6)
        or a
        sbc hl,de
        ld a,h
        or a
        jr z,EnemyWindow
        inc a
        jr z,EnemyAbove
        cp 2
        jr nz,EnemyRetire
        ld a,l
        cp 140                  ; below the view: 256..395 survive
        jr c,EnemyHidden
        jr EnemyRetire
EnemyAbove:
        ld a,l
        cp 140                  ; above the view: -116..-1 survive
        jr nc,EnemyHidden
EnemyRetire:
        ld (ix+0),0
        jr EnemyHidden
EnemyWindow:
        ld b,l
        ld l,(ix+2)
        ld h,(ix+3)
        ld de,(CameraWorld)
        or a
        sbc hl,de
        ld a,h
        or a
        jr nz,EnemyOutsideRoad
        ld a,l
        sub 8
        cp 248
        jr nc,EnemyHidden
        or a
        jr z,EnemyHidden
        ld (ix+18),a
        ld (ix+19),b
        ld hl,(EnemyWriting)
        ld (hl),a
        inc hl
        ld (hl),b
        inc hl
        ld c,(ix+7)
        ld (hl),c
        inc hl
        ld c,(ix+8)
        ld (hl),c
        inc hl
        ld (EnemyWriting),hl
        ld (iy+0),a
        ld (iy+1),b
        ld a,(ix+13)
        or (ix+17)
        ld (iy+2),a
        ld a,(ix+0)
        ld (iy+3),a
        ret
EnemyOutsideRoad:
        ld a,(Stage)
        cp 2                     ; $14412 retains off-screen traffic in the freeway
        jr z,EnemyHidden
        ; $1441C..$14438 removes an already invisible actor outside the
        ; world-camera interval. It must not reappear a full P1 map away.
        ld a,(ix+18)
        or a
        jr nz,EnemyHidden
        ld (ix+0),a
EnemyHidden:
        xor a
        ld (ix+18),a
        ld (iy+0),a
        ret
