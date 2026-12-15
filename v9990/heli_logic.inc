; $176EA and $17902 create and fly the city's and freeway's helicopter.
; Positions retain eight fractional bits as in the arcade.
HeliActive equ 0cf00h
HeliXFrac equ 0cf01h
HeliX equ 0cf02h
HeliYFrac equ 0cf04h
HeliY equ 0cf05h
HeliVX equ 0cf07h
HeliVY equ 0cf09h
HeliLock equ 0cf0bh
HeliSame equ 0cf0ch
HeliGridX equ 0cf0dh
HeliGridY equ 0cf0eh
HeliBombTile equ 0cf0fh
HeliScreenX equ 0cf10h
HeliScreenY equ 0cf12h
HeliRotorPhase equ 0cf14h
HeliNativeZoom equ 0cf15h
HeliShots equ 0cf16h            ; three slots: age, X16, Y fraction, Y16, VY16
HeliSheetNext equ HeliShots+24
HeliFallTicks equ HeliSheetNext+1
HeliRanchWanted equ HeliFallTicks+1
HeliRanchPage equ HeliRanchWanted+1
HeliTargetX equ HeliRanchPage+1 ; $8201A/$82018: first rotor quadrant in screen coordinates
HeliTargetY equ HeliTargetX+2
HeliHitPending equ HeliTargetY+2
HeliTargetXFrac equ HeliHitPending+1
HeliDrawX equ HeliTargetXFrac+1
HeliDrawY equ HeliDrawX+2
HeliEnd equ HeliDrawY+2

HeliTick:
        ld hl,(Distance)
        ld a,(Stage)
        or a
        jr nz,HeliEarlyGate
        ld a,(StageLap)
        or a
        jr nz,HeliEarlyGate
        ld a,h
        cp 32                   ; $17694: 8192px on the first qualifying run
        ret c
HeliEarlyGate:
        ld a,h
        cp 4                    ; 1024px on the freeway and later qualifying laps
        ret c
        ld a,(HeliActive)
        or a
        jp z,HeliSpawn
        cp 2
        jp z,HeliFall
        cp 3
        jp z,HeliBombsOnly
        cp 4
        jp z,HeliWreck
        cp 5
        jp z,HeliRetreat
        ld a,(Stage)
        cp 4
        jr nz,HeliCityExit
        bit 7,h                 ; ranch retires at D=$8000 in all three difficulty rows
        jr nz,HeliTurnAway
        jr HeliChase
HeliCityExit:
        or a
        jr nz,HeliChase
        ld a,h
        cp 055h                 ; first qualifying run exit at $5500 ($1CCBA)
        jr c,HeliChase
        ld a,(StageLap)
        or a
        jr nz,HeliChase         ; later laps use $FFFF
HeliTurnAway:
        ld a,(HeliHitPending)   ; $17968 gives the hit precedence over retreat
        or a
        jr nz,HeliChase
        ld a,5
        ld (HeliActive),a
        jp HeliRetreat
HeliSpawn:
        xor a
        ld (HeliRotorPhase),a
        ld (HeliLock),a
        ld (HeliXFrac),a
        ld (HeliYFrac),a
        ld (HeliVX),a
        ld (HeliVX+1),a
        ld a,128
        ld (HeliNativeZoom),a
        ld a,(Stage)
        or a
        ld de,0c0c0h
        jr nz,HeliSetGrid
        ld de,0e0f0h            ; $179FA/$17A16: 16px horizontal, 32px forward
HeliSetGrid:
        ld (HeliGridX),de
        ld a,1
        ld (HeliActive),a
        ld de,160               ; $17784 puts the centre 160px ahead
        add hl,de
        ld (HeliY),hl
        ld hl,(CameraWorld)
        inc h
        inc h                   ; $1779E begins 512px off the right side
        ld (HeliX),hl
        ld hl,(DriveSpeed)
        ld (HeliVY),hl
HeliChase:
        ld a,(PlayerX)
        add a,8
        ld e,a
        ld d,0
        ld hl,(CameraWorld)
        add hl,de
        ; The joystick's lateral bias anticipates the driver's next cell.
        ; $17F20 indexes the current steering speed in an eight-byte row.
        ld a,(Keys)
        and 090h
        jr z,HeliAimJitter
        ld c,a
        ld a,(DriveSpeed+1)
        add a,a
        add a,a
        add a,a
        inc a
        ld e,a
        ld d,0
        push hl
        ld hl,HeliLead
        add hl,de
        ld e,(hl)
        pop hl
        bit 7,c
        jr z,HeliAimLeft
        add hl,de
        jr HeliAimJitter
HeliAimLeft:
        or a
        sbc hl,de
HeliAimJitter:
        ld de,16
        ld a,(Frames)
        bit 4,a
        jr nz,HeliAimAdd
        ld de,-16
HeliAimAdd:
        add hl,de
        ld a,(HeliGridX)
        ld c,a
        and l
        ld l,a
        ld de,(HeliX)
        ld a,e
        and c
        ld e,a
        or a
        sbc hl,de
        ld a,1
        ld (HeliSame),a
        jr z,HeliAimForward
        xor a
        ld (HeliSame),a
        ld a,(Stage)
        cp 2
        ld de,8
        ld c,3
        jr z,HeliSteer
        ld e,4                  ; $8203A/$8203C in the CITYBOMB recording
        ld c,1
HeliSteer:
        bit 7,h
        ld hl,(HeliVX)
        jr nz,HeliFlyLeft
        add hl,de
        bit 7,h
        jr nz,HeliSetVX
        ld a,h
        cp c
        jr c,HeliSetVX
        ld h,c
        ld l,0
        jr HeliSetVX
HeliFlyLeft:
        or a
        sbc hl,de
        bit 7,h
        jr z,HeliSetVX
        xor a
        sub c
        ld c,a
        ld a,h
        cp c
        jr nc,HeliSetVX
        ld h,c
        ld l,0
HeliSetVX:
        ld (HeliVX),hl
        ld b,h
        ld c,l
        ld hl,HeliXFrac
        call HeliIntegrate
HeliAimForward:
        ld hl,(Distance)
        ld de,80+127
        add hl,de
        ld a,(Frames)
        bit 4,a
        jr nz,HeliAimRange
        ld de,-32
        ld a,(Stage)
        or a
        jr nz,HeliJitterRange
        ld e,0f0h               ; $17A12 only subtracts 16 in the city
HeliJitterRange:
        add hl,de
HeliAimRange:
        ld a,(HeliGridY)
        ld c,a
        and l
        ld l,a
        ld de,(HeliY)
        ld a,e
        and c
        ld e,a
        or a
        sbc hl,de
        jr z,HeliAligned
        xor a
        ld (HeliSame),a
        bit 7,h
        jr nz,HeliBrake
        ld hl,(HeliVY)
        ld de,16
        add hl,de
        ex de,hl
        ld hl,(DriveSpeed)
        inc h
        or a
        sbc hl,de
        jr nc,HeliSetVY
        add hl,de
        ex de,hl
        jr HeliSetVY
HeliBrake:
        ld hl,(HeliY)
        ld de,(Distance)
        or a
        sbc hl,de
        ld de,0
        bit 7,h
        jr nz,HeliBrakeNear
        ld a,h
        cp 2
        jr nc,HeliSetVY
HeliBrakeNear:
        ld hl,(HeliVY)
        ld de,-8
        add hl,de
        bit 7,h
        jr nz,HeliMinVY
        ld a,h
        cp 4
        jr nc,HeliBrakeSave
HeliMinVY:
        ld hl,0400h
HeliBrakeSave:
        ex de,hl
HeliSetVY:
        ld (HeliVY),de
HeliAligned:
        ld bc,(HeliVY)
        ld hl,HeliYFrac
        call HeliIntegrate
        ld a,(HeliSame)
        or a
        jr z,HeliProject
        ld a,(Stage)
        cp 4
        ld a,5                  ; first-lap city $0501 and freeway $0583
        jr nz,HeliLockTarget
        ld a,9                  ; first-lap ranch $0901 at $8203E
HeliLockTarget:
        ld hl,HeliLock
        inc (hl)
        ld c,a
        ld a,(hl)
        cp c
        jr c,HeliProject
        ld (hl),0
        call HeliDrop
HeliProject:
        ; The native rotor plays every 16 ticks within its 288px sound window.
        call HeliProjectCenter
        ld hl,(HeliY)
        ld de,(Distance)
        or a
        sbc hl,de
        ex de,hl
        ld a,(Frames)
        and 15
        jr nz,HeliRotor
        ld hl,288
        or a
        sbc hl,de
        jr c,HeliRotor
        ld hl,(HeliScreenX)
        ld de,288
        or a
        sbc hl,de
        call c,HeliRotorSound
HeliRotor:
        ld hl,HeliRotorPhase
        inc (hl)
        ld a,(hl)
        and 3
        jr nz,HeliPoseIndex
        ; $17EFC changes the virtual zoom every fourth frame, even when
        ; drawing the fixed-size P1 rotor. The value determines the fall time.
        bit 7,(hl)
        ld hl,HeliNativeZoom
        jr nz,HeliZoomUp
        dec (hl)
        jr HeliRotorZero
HeliZoomUp:
        inc (hl)
HeliRotorZero:
        xor a
HeliPoseIndex:
        push af
        call HeliTarget
        ld a,(HeliActive)
        cp 1
        call z,HeliTestHit
        pop af
        add a,a
        ld e,a
        ld d,0
        add a,6
        ld (HeliSheetNext),a    ; Present publishes the sheet and SAT on the same VBlank
        ld hl,HeliPoses
        add hl,de
        ld e,(hl)
        inc hl
        ld d,(hl)
        ex de,hl
        ld a,(hl)
        ld (HeliBombTile),a
        inc hl
        ; All rotor tiles are within X-28..X+23 and Y-33..Y+21.
        ; Skip a wholly invisible rotor, while still testing its shadow.
        push hl
        ld hl,(HeliScreenX)
        ld de,38
        add hl,de
        ld de,322
        or a
        sbc hl,de
        jp nc,HeliRotorHidden
        ld hl,(HeliScreenY)
        ld de,37
        add hl,de
        ld de,274
        or a
        sbc hl,de
        jp nc,HeliRotorHidden
        ld hl,(HeliScreenX)
        ld de,-32
        add hl,de
        ld (HeliDrawX),hl
        ld hl,(HeliScreenY)
        dec de
        add hl,de
        ld (HeliDrawY),hl
        pop hl
        ld (HeliSatFirst),ix
        ld b,(hl)
        inc hl
        ; All three courses share the same rotor geometry. Check clipping
        ; and SAT space once, including the ranch's relocated pattern row.
        ld de,(HeliDrawX)
        ld a,d
        or a
        jr nz,HeliPieces
        ld a,e
        cp 201
        jr nc,HeliPieces
        ld de,(HeliDrawY)
        ld a,d
        or a
        jr nz,HeliTopFast
        ld a,e
        cp 133
        jr nc,HeliPieces
        jr HeliHullCapacity
HeliTopFast:
        inc a
        jr nz,HeliPieces
        ld a,e
        cp 256-69               ; -70 would narrow to visible Y=186
        jr c,HeliPieces
HeliHullCapacity:
        ld a,ixh
        cp (SatBuffer+125*4-44)/256
        jr c,HeliPiecesFast
        jr nz,HeliPieces
        ld a,ixl
        cp ((SatBuffer+125*4-44)&255)+1
        jr c,HeliPiecesFast
HeliPieces:
        push bc
        ld de,(HeliDrawX)
        ld a,(hl)
        inc hl
        add a,e
        ld e,a
        jr nc,HeliPieceXReady
        inc d
HeliPieceXReady:
        ld c,(hl)
        inc hl
        ld b,0
        bit 7,c
        jr z,HeliTileOffset
        dec b
HeliTileOffset:
        push hl
        ld hl,(HeliDrawY)
        add hl,bc
        ex (sp),hl
        ld c,(hl)
        inc hl
        ld b,HeliPalette
        ex (sp),hl
        call HeliSprite
        pop hl
        pop bc
        djnz HeliPieces
HeliPiecesDone:
        call HeliForegroundEnd
        jr HeliShadow
HeliPiecesFast:
        ld c,0
        ld a,(Stage)
        cp 4
        jr nz,HeliFillStart
        ld c,64-240+256         ; ranch patterns 64..74 instead of 240..250
HeliFillStart:
        ld iyl,e
        ld a,(HeliDrawX)
        ld iyh,a
        push ix
        pop de
HeliFillPiece:
        inc hl
        ld a,(hl)
        add a,iyl
        cp 187
        jr c,HeliFillVisible
        cp 240                  ; negative SAT rows -16..-1 are partly visible
        jr c,HeliFillClipped
HeliFillVisible:
        ld (de),a
        inc hl
        inc de
        ld a,(hl)
        add a,c
        ld (de),a
        inc de
        dec hl
        dec hl
        ld a,(hl)
        add a,iyh
        ld (de),a
        inc de
        ld a,HeliPalette
        ld (de),a
        inc de
        inc hl
HeliFillClipped:
        inc hl
        inc hl
        djnz HeliFillPiece
        push de
        pop ix
        ld a,c
        or a
        jr z,HeliPiecesDone
        ; Request the ranch DMA only if a quadrant actually survived clipping.
        ld hl,(HeliSatFirst)
        sbc hl,de
        jr z,HeliPiecesDone
        ld a,(HeliSheetNext)
        ld (HeliRanchWanted),a
        jr HeliPiecesDone
HeliRotorHidden:
        pop hl
HeliShadow:
        ld a,(HeliRotorPhase)
        and 1
        jr z,HeliBombsOnly
        ; $17F80 offsets the shadow one quadrant down and left. Its SAT
        ; visibility alternates every frame in $17FA4.
        ld hl,(HeliScreenX)
        ld de,-39
        add hl,de
        ex de,hl
        ld hl,(HeliScreenY)
        ld bc,24
        add hl,bc
        ld bc,BombPalette*256+250
        call HeliSprite
HeliBombsOnly:
        ld iy,HeliShots
        call HeliBomb
        ld iy,HeliShots+8
        call HeliBomb
        ld iy,HeliShots+16
        jp HeliBomb

HeliProjectCenter:
        ld hl,(HeliX)
        ld de,(CameraWorld)
        or a
        sbc hl,de
        ld (HeliScreenX),hl
        ld hl,(Distance)
        ld de,207+GameShift
        add hl,de
        ld de,(HeliY)
        or a
        sbc hl,de
        ld (HeliScreenY),hl
        ret

HeliTarget:
        ; The native target is the first of four sprites, not the centre of
        ; the combined image. $17CBE subtracts its quadrant offset. $D71C
        ; then adjusts a 32px sprite's origin for its current zoom.
        ld a,(HeliNativeZoom)
        sub 96
        cp 34
        jr nc,HeliFarTarget
        add a,a
        ld e,a
        ld d,0
        ld hl,HeliTargetOffsets
        add hl,de
        ld e,(hl)
        inc hl
        ld d,(hl)                  ; combined displacement Q8.8
        jr HeliShiftTarget
HeliFarTarget:
        ; $1834E[v] = floor(524288/v). Extend the DIVU result by four
        ; bits, then add 16*floor(32768/v)-4096 for the sprite origin.
        add a,96
        call BazZoomQuotient
        ld e,l
        ld d,h
        add hl,hl
        add hl,hl
        add hl,hl
        add hl,hl
        ex de,hl
        ld b,4
        call BazDivideZoom
        add hl,de
        ld a,h
        sub 16
        ld d,a
        ld e,l
HeliShiftTarget:
        ld a,(HeliXFrac)
        sub e
        ld (HeliTargetXFrac),a
        ld hl,(HeliScreenX)
        ld a,l
        sbc a,d
        ld l,a
        jr nc,HeliTargetColumn
        dec h
HeliTargetColumn:
        ld (HeliTargetX),hl
        ld a,(HeliYFrac)
        sub e
        ld hl,(HeliScreenY)
        ld a,l
        adc a,d
        ld l,a
        jr nc,HeliTargetLine
        inc h
HeliTargetLine:
        ld (HeliTargetY),hl
        ret
HeliTestHit:
        ld hl,HeliHitPending
        ld a,(hl)
        ld (hl),0
        or a
        jr nz,HeliShotDown
        ; $6978 calls $6A20 only on the apex transition. The height
        ; remains at its maximum for several subsequent falling ticks.
        ld a,(PickGear)
        bit 1,a
        ret z
        ld a,(DriveJumpPhase)
        cp 3
        ret nz
        ld hl,(DriveJumpVel)
        ld a,h
        or l
        ret nz
        ; At the wing apex the player uses a 32px sprite with divisor
        ; 56. $D71C subtracts 5264/256 from its world X and Y.
        ld a,(DriveXFrac)
        sub 144
        ld a,(PlayerX)
        sbc a,12                    ; +8 (chassis centre) - 20, and borrow
        ld e,a
        ld d,0
        jr nc,HeliWingX
        dec d
HeliWingX:
        ld a,(DriveScrollFrac)
        cp 144
        ld hl,PlayerY+20
        jr nc,HeliWingY
        inc hl
HeliWingY:
        call HeliInBox
        ret nc
        call AudioLand              ; $292A (logical $50)
HeliShotDown:
        ld a,2
        ld (HeliActive),a
        xor a
        ld (HeliFallTicks),a         ; initialize on the next helicopter tick
        ret

; floor(2048*256/z) + 16*floor(32768/z) - 4096 for divisors 96..129.
HeliTargetOffsets:
        dw 6821,6701,6597,6479,6378,6278,6180,6082
        dw 5985,5889,5794,5699,5606,5513,5422,5347
        dw 5257,5167,5095,5007,4935,4865,4779,4709
        dw 4641,4556,4489,4422,4356,4290,4225,4160
        dw 4096,4032
HeliRetreat:
        ; $182C6 exits to the right, braking until the road scrolls past.
        ld bc,0100h
        ld hl,HeliXFrac
        call HeliIntegrate
        ld hl,(HeliVY)
        ld de,8
        or a
        sbc hl,de
        jr nc,HeliRetreatSpeed
        ld hl,0
HeliRetreatSpeed:
        ld (HeliVY),hl
        ld b,h
        ld c,l
        ld hl,HeliYFrac
        call HeliIntegrate
        ld hl,(HeliY)
        ld de,128
        add hl,de
        ld de,(Distance)
        or a
        sbc hl,de
        jp nc,HeliProject
        ld a,3
        ld (HeliActive),a
        jp HeliBombsOnly
HeliFall:
        ld a,(HeliFallTicks)
        or a
        jr nz,HeliFallMove
        ld hl,(DriveSpeed)
        ld (HeliVY),hl
        ld hl,(HeliTargetX)
        ld de,128
        or a
        sbc hl,de
        ld hl,192
        jr c,HeliSetFallVX
        jr nz,HeliFallLeft
        ld a,(HeliTargetXFrac)
        or a
        jr z,HeliSetFallVX
HeliFallLeft:
        ld hl,-192
HeliSetFallVX:
        ld (HeliVX),hl
HeliFallMove:
        ld bc,(HeliVX)
        ld hl,HeliXFrac
        call HeliIntegrate
        ld bc,(HeliVY)
        ld hl,HeliYFrac
        call HeliIntegrate
        call HeliProjectCenter
        ld a,(Frames)
        and 15
        jr nz,HeliFallZoom
        ld hl,(HeliScreenX)
        ld de,288
        or a
        sbc hl,de
        jr nc,HeliFallZoom
        ld hl,(HeliY)
        ld de,(Distance)
        or a
        sbc hl,de
        ld de,288
        or a
        sbc hl,de
        call c,AudioHeliFall        ; $18118, command $0C in the sound CPU
HeliFallZoom:
        ld hl,HeliNativeZoom
        inc (hl)
        ld a,192
        sub (hl)
        jr z,HeliImpact
        ld (HeliFallTicks),a
        ld a,(Frames)
        rra
        jr nc,HeliFallPose
        ld hl,HeliRotorPhase
        inc (hl)
HeliFallPose:
        ld a,(BazState)             ; $9272 still sees the falling primary quadrant
        dec a
        cp 3
        call c,HeliTarget           ; only prepare for a shell on the rail or in flight
        ld (HeliSatFirst),ix
        call HeliDrawFall
        call HeliForegroundEnd
        jp HeliBombsOnly
HeliImpact:
        ld (hl),96                  ; $18140, main sprite becomes the explosion
        ld a,4
        ld (HeliActive),a
        ld a,64
        ld (HeliFallTicks),a
        ; At divisor 96 the centre of the primary quadrant is 21 1/3 px
        ; left and behind the final rotor centre. Freeze that world position.
        ld bc,-5461
        ld hl,HeliXFrac
        call HeliIntegrate
        ld hl,HeliYFrac
        call HeliIntegrate
        call HeliAward
        jr HeliWreckShow
HeliWreck:
        ld hl,HeliFallTicks
        dec (hl)
        jr nz,HeliWreckShow
        xor a
        ld (HeliActive),a
        jp HeliBombsOnly
HeliWreckShow:
        call HeliProjectCenter
        ld de,1360                  ; $D71C at 96, world anchor is already a quadrant
        call HeliShiftTarget
        call HeliDrawImpact
        jp HeliBombsOnly

; Record only the airborne hull. Hover shadows, bombs and ground impacts
; stay in their ordinary order. An entirely clipped hull has length zero.
HeliForegroundEnd:
        ld (HeliSatPast),ix
        push ix
        pop hl
        ld de,(HeliSatFirst)
        or a
        sbc hl,de
        ld a,l
        ld (HeliSatBytes),a
        ret

; Q16.8 at HL += signed Q8.8 in BC.
HeliIntegrate:
        ld a,(hl)
        add a,c
        ld (hl),a
        inc hl
        ld a,(hl)
        adc a,b
        ld (hl),a
        inc hl
        ld a,0
        bit 7,b
        jr z,HeliCarry
        dec a
HeliCarry:
        adc a,(hl)
        ld (hl),a
        ret

HeliDrop:
        ld a,(HeliShots)
        or a
        ret nz
        ld a,(HeliShots+8)
        or a
        ret nz
        ld a,(HeliShots+16)
        or a
        ret nz
        call HeliBombSound
        ld a,(Stage)
        cp 2
        jr z,HeliSalvo
        ld iy,HeliShots
        ld hl,(HeliX)
        jp HeliCreateBomb       ; $17DD2, flag $01: one bomb centred on the rotor
HeliSalvo:
        ld iy,HeliShots
        ld hl,(HeliX)
        ld de,-32
        add hl,de
        call HeliCreateBomb
        ld iy,HeliShots+8
        ld hl,(HeliX)
        call HeliCreateBomb
        ld iy,HeliShots+16
        ld hl,(HeliX)
        ld de,32
        add hl,de
HeliCreateBomb:
        ld (iy+0),1
        ld (iy+1),l
        ld (iy+2),h
        ld hl,(HeliY)
        ld de,-16
        add hl,de
        ld (iy+3),0
        ld (iy+4),l
        ld (iy+5),h
        ld hl,(DriveSpeed)
        ld a,h
        or a
        jr z,HeliBombSlow
        dec h
        jr HeliBombVel
HeliBombSlow:
        ld hl,0100h
HeliBombVel:
        ld (iy+6),l
        ld (iy+7),h
        ret

HeliBomb:
        ld a,(iy+0)
        or a
        ret z
        cp 33
        jr nc,HeliOnRoad
        push iy
        pop hl
        inc hl
        inc hl
        inc hl
        ld c,(iy+6)
        ld b,(iy+7)
        call HeliIntegrate
HeliOnRoad:
        ld a,(iy+0)
        cp 42
        jr nc,HeliBombScreen
        inc (iy+0)
HeliBombScreen:
        ld l,(iy+4)
        ld h,(iy+5)
        ld de,(Distance)
        or a
        sbc hl,de
        bit 7,h
        jr z,HeliBombWorld
        ld (iy+0),0
        ret
HeliBombWorld:
        ex de,hl
        ld hl,207+GameShift
        or a
        sbc hl,de
        ld (HeliScreenY),hl
        ld l,(iy+1)
        ld h,(iy+2)
        ld de,(CameraWorld)
        or a
        sbc hl,de
        ld (HeliScreenX),hl
        ld a,(iy+0)
        cp 33
        jp c,HeliFalling
        ; Three arcade probes at impact, compressed to the chassis rectangle.
        ; A crater keeps its world position until it scrolls away. The
        ; stopped driver must be able to restart after a hit on that crater.
        bit 7,(iy+7)            ; falling velocity is unused once on the road
        jr nz,HeliBlast
        ld a,(Cooldown)
        or a
        jr nz,HeliBlast
        ; $18096 marks a road contact even with the saws equipped.
        ld a,(DriveAirborne)
        or a
        jr nz,HeliBlast
        ld a,(PlayerBlast)
        or a
        jr nz,HeliBlast
        ld de,(HeliScreenY)
        ld hl,PlayerY+12
        or a
        sbc hl,de
        ld a,h
        or a
        jr nz,HeliBlast
        ld a,l
        cp 25
        jr nc,HeliBlast
        ld a,(PlayerX)
        add a,20
        ld l,a
        ld h,0
        ld de,(HeliScreenX)
        or a
        sbc hl,de
        ld a,h
        or a
        jr nz,HeliBlast
        ld a,l
        cp 25
        jr nc,HeliBlast
        set 7,(iy+7)            ; this particular crater has hit the player
        push ix
        push iy
        call HeliDamage
        pop iy
        pop ix
HeliBlast:
        ; One capacity check for the four resident crater tiles. Preserve
        ; the individual-sprite path when the remaining SAT is almost full.
        call HeliQuadRoom
        jr nc,HeliBlastPartial
        ld hl,(HeliScreenX)
        ld (VolcX),hl
        ld hl,(HeliScreenY)
        ld (VolcY),hl
        ld c,252               ; native 105, char RAM bank 10
        ld a,(Stage)
        cp 4
        jr nz,HeliBlastPalette
        ld c,85
HeliBlastPalette:
        ld b,BombPalette
        jp EmitResidentQuad
HeliBlastPartial:
        ld c,252
        ld b,BombPalette
        ld hl,(HeliScreenX)
        ld de,-16
        add hl,de
        ex de,hl
        ld hl,(HeliScreenY)
        ld a,l
        sub 17
        ld l,a
        jr nc,HeliGroundY
        dec h
HeliGroundY:
        push hl
        push de
        call HeliPair
        pop de
        pop hl
        ld bc,16
        add hl,bc
        ld c,254
        ld b,BombPalette
HeliPair:
        push hl
        push de
        push bc
        call HeliSprite
        pop bc
        pop de
        pop hl
        inc c
        ex de,hl
        push bc
        ld bc,16
        add hl,bc
        pop bc
        ex de,hl
        jr HeliSprite
HeliFalling:
        ld hl,(HeliScreenX)
        ld de,-8
        add hl,de
        ex de,hl
        ld hl,(HeliScreenY)
        ld bc,-9
        add hl,bc
        ld a,(HeliBombTile)
        ld c,a
        ld b,BombPalette
; DE = screen X, HL = screen Y minus 1, B = flags, C = resident tile.
HeliSprite:
        ld a,d
        or a
        jr z,HeliSpriteY
        inc a
        ret nz
        ld a,e
        cp 241
        ret c
        set 0,b
        set 1,b
HeliSpriteY:
        ld a,h
        or a
        jr nz,HeliAbove
        ld a,l
        cp 204
        ret nc
        jr HeliWrite
HeliAbove:
        inc a
        ret nz
        ld a,l
        cp 240
        ret c
HeliWrite:
        ld a,l
        sub 187
        cp 17
        jr nc,HeliLayer
        set 5,b
HeliLayer:
        ld a,c
        cp 240
        jr c,HeliSat
        ld a,(Stage)
        cp 4
        jr nz,HeliSat
        ld a,c
        cp 251
        jr c,HeliRanchRotor
        sub 167                 ; bomb and crater stay resident at ranch patterns 84..88
        ld c,a
        jr HeliSat
HeliRanchRotor:
        sub 176                 ; rotor and shadow use ranch patterns 64..74
        ld c,a
        ld a,(HeliSheetNext)
        ld (HeliRanchWanted),a  ; request a DMA only when a rotor/shadow piece is visible
HeliSat:
        ld a,ixh
        cp (SatBuffer+125*4)/256
        jr c,HeliSatWrite
        ret nz
        ld a,ixl
        cp (SatBuffer+125*4)&255
        ret nc
HeliSatWrite:
        ld (ix+0),l
        ld (ix+1),c
        ld (ix+2),e
        ld (ix+3),b
        push de
        ld de,4
        add ix,de
        pop de
        ret

; Carry if all four entries fit. The cursor is always four-byte aligned.
HeliQuadRoom:
        push ix
        pop hl
        ld de,SatBuffer+122*4
        or a
        sbc hl,de
        ret
HeliLead:
        db 127,127,127,127,127,127,127,127,0,127,254,254,254,254,254,254
        db 0,63,127,127,254,254,254,254,0,42,42,127,254,254,254,254
        db 0,31,63,63,127,254,254,254,0,31,42,63,127,127,254,254
        db 0,31,42,63,63,63,127,254,0,0,42,63,63,127,127,127
        db 0,0,127,127,127,127,127,127
        include "heli_poses.inc"
