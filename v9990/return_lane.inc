; Actor bank. $89F2 first tests the current viewport. On failure $8B2C
; moves the search sideways before $8BF2 advances the track in 8px steps.
ReturnFindLanding:
        ld hl,(ReturnWorldX)
        bit 7,h
        jr z,ReturnPan
        ld a,(ImpactLastSafe)
        ld e,a
        ld d,PlayerY
        call ReturnVisibleLane
        jr nc,ReturnSearchWorld
        push de
        ld a,8
        call ImpactWorldX
        call LandingSurface
        pop de
        jr nc,ReturnSearchWorld
        jr ReturnLand
ReturnSearchWorld:
        ld a,(PlayerX)
        ld e,a
        ld a,8
        call ImpactWorldX
        call FindWorldLane
        jr nc,ReturnAdvance
        ld (ReturnWorldX),hl
ReturnPan:
        ; Use the existing tile ring. Only the normal frame publisher writes
        ; the horizontal scroll and the reprojected sprites to the V9990.
        ld de,(CameraWorld)
        or a
        sbc hl,de
        ld a,h
        or a
        jr nz,ReturnPanSide
        ld a,l
        sub 8
        cp 24
        jr c,ReturnPanSide
        cp 216
        jr nc,ReturnPanSide
        ld e,a
ReturnLand:
        ld a,e
        ld (PlayerX),a
        jp AudioReturn
ReturnPanSide:
        ld hl,(ReturnWorldX)
        ld de,128
        or a
        sbc hl,de
        jr nc,ReturnClampRight
        ld hl,0
ReturnClampRight:
        ld a,h
        cp 2
        jr c,ReturnPanStep
        ld hl,512
ReturnPanStep:
        ld b,3
ReturnPanPixel:
        push hl
        ld de,(CameraWorld)
        or a
        sbc hl,de
        pop hl
        jr z,ReturnAtCamera
        jr c,ReturnPanLeft
        inc de
        jr ReturnStorePan
ReturnPanLeft:
        dec de
ReturnStorePan:
        call RecoveryCamera
        djnz ReturnPanPixel
        jr ReturnKeepHidden
ReturnAtCamera:
        ld hl,(ReturnWorldX)
        or a
        sbc hl,de
        ld a,l
        sub 8
        ld e,a
        jr ReturnLand
ReturnAdvance:
        ; Bound the forward search and leave the goal to normal racing.
        ld a,(ReturnSearchRows)
        cp 32
        jr nc,ReturnFallback
        ld hl,(Distance)
        ld de,8
        add hl,de
        ld de,(RouteEnd)
        or a
        sbc hl,de
        jr nc,ReturnFallback
        ld hl,ReturnSearchRows
        inc (hl)
        ld a,ReturnTicks+1
        ld (PlayerBlast),a
        ld a,8
        ld (Rate),a
        jp AdvanceRoad
ReturnFallback:
        ld e,120
        jr ReturnLand
ReturnKeepHidden:
        ld a,ReturnTicks+1
        ld (PlayerBlast),a
        ret

RecoveryCamera:
        ld (CameraWorld),de
        ld a,e
        ld (CameraX),a
        xor a
        ld (CameraFraction),a
        ret

; Once a slippery strip has pushed us off the normal route, remember the
; direction until we reach other terrain. Keep the centre on screen as it
; slides beyond a viewport edge.
SlideTowardsRoad:
        ld a,(SlideDirection)
        or a
        jr nz,SlideWorldStep
        ld a,(PlayerX)
        ld e,a
        ld a,8
        call ImpactWorldX
        push bc
        call FindWorldLane
        pop bc
        ret nc
        or a
        sbc hl,bc
        ld a,1
        jr nc,SlideStoreDirection
        ld a,-1
SlideStoreDirection:
        ld (SlideDirection),a
SlideWorldStep:
        ld c,a
        ld a,(PlayerX)
        bit 7,c
        jr nz,SlideWorldLeft
        cp 215
        jr c,SlideWorldChassis
        ld de,(CameraWorld)
        ld a,d
        cp 2
        ret nc
        inc de
        jr RecoveryCamera
SlideWorldLeft:
        cp 25
        jr nc,SlideWorldChassis
        ld de,(CameraWorld)
        ld a,d
        or e
        ret z
        dec de
        jr RecoveryCamera
SlideWorldChassis:
        add a,c
        ld (PlayerX),a
        ret

; BC = initial world X. Check neighbouring land at 8px intervals in both
; directions. Leave a margin for the chassis at the edges of the course.
FindWorldLane:
        ld h,b
        ld l,c
        ld de,0
WorldLaneNext:
        push hl
        push de
        add hl,de
        call WorldLaneCandidate
        pop de
        jr c,WorldLaneFound
        pop hl
        push hl
        push de
        or a
        sbc hl,de
        call WorldLaneCandidate
        pop de
        jr c,WorldLaneFound
        pop hl
        ld a,e
        add a,8
        ld e,a
        jr nc,WorldLaneNext
        inc d
        ld a,d
        cp 3
        jr c,WorldLaneNext
        or a
        ret
WorldLaneFound:
        pop de
        ret
WorldLaneCandidate:
        ld a,h
        cp 3
        jr nc,WorldLaneInvalid
        or a
        jr nz,WorldLaneRightEdge
        ld a,l
        cp 16
        jr c,WorldLaneInvalid
WorldLaneRightEdge:
        ld a,h
        cp 2
        jr nz,WorldLaneProbe
        ld a,l
        cp 240
        jr nc,WorldLaneInvalid
WorldLaneProbe:
        ld b,h
        ld c,l
        push hl
        call LandingSurface
        pop hl
        ret
WorldLaneInvalid:
        or a
        ret

; BC = landing centre. Like $8C72, check lateral clearance plus the strip
; ahead of the car. Reject lethal terrain and the slippery cliff.
LandingSurface:
        ld hl,(Distance)
        ld de,207+GameShift-PlayerY
        add hl,de
        call LandingPoint
        ret nc
        ld de,8
        add hl,de
        call LandingPoint
        ret nc
        ld de,16
        add hl,de
        call LandingPoint
        ret nc
        ld de,-24
        add hl,de
        ld a,c
        sub 8
        ld c,a
        jr nc,LandingLeft
        dec b
LandingLeft:
        call LandingPoint
        ret nc
        ld a,c
        add a,16
        ld c,a
        jr nc,LandingPoint
        inc b
LandingPoint:
        push hl
        call ActorMaterial
        ld e,a
        ld d,0
        ld hl,ImpactClasses
        add hl,de
        ld a,(hl)
        cp 2
        pop hl
        ret
