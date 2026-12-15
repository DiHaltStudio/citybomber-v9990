; IX points to the next SAT record. Arcade geometry is relative to the player's centre.
DrawWreckScene:
        ld a,c                    ; PlayerBlast counts down through both scenes
        cp ReturnTicks+1
        jr nc,DrawWreckBefore
        ld a,ReturnTicks
        sub c
        add a,a
        ld hl,ReturnIndex
        jp JumpOffset
DrawWreckBefore:
        sub ReturnTicks+3
        ret c                     ; three hidden ticks between wreck and return
        ret z
        ld c,a                    ; ticks remaining in splash or burn
        ld a,(WreckKind)
        cp 6
        ret z                     ; ImpactDraw owns the ordinary explosion
        cp 7
        jr nz,DrawFire
        ld a,c
        ld hl,JumpPoseSplash0
        cp 19
        jp nc,JumpDraw
        ld hl,JumpPoseSplash1
        cp 10
        jp nc,JumpDraw
        ld hl,JumpPoseSplash2
        jp JumpDraw
DrawFire:
        ld a,c
        ld hl,JumpPoseBurn0
        cp 69
        jp nc,JumpDraw
        ld hl,JumpPoseBurn1
        cp 52
        jp nc,JumpDraw
        ld hl,JumpPoseBurn2
        cp 35
        jp nc,JumpDraw
        cp 18
        jp c,JumpDraw
        ld hl,JumpPoseBurn3
        jp JumpDraw

DrawSkiddingPlayer:
        ; Each of the four chassis has four pages of four headings.
        ld a,(DriveNoseUp)      ; raised nose selects the next four pages
        add a,a
        add a,a
        add a,SpinFirstPage
        ld b,a
        ld a,(DriveJumpLimit)
        cp 72
        ld a,b
        jr nz,SpinBodyReady
        add a,8                 ; wing variants
SpinBodyReady:
        ld b,a
        ld a,(DriveShowHeading)
        ld c,a                  ; units of four patterns per heading
        rrca
        rrca
        rrca
        rrca
        and 3
        add a,b
        ld (JumpWanted),a
        ld a,c
        and 12
        add a,32
        ld c,a
        ld a,(PlayerX)
        ld e,a
        ld d,PlayerY-18         ; native SAT at board X=64, centre screen Y=178
        ld a,040h
        jp EmitCarParts
DrawChassis:
        ld a,(DriveSpin)
        or a
        jr nz,DrawSkiddingPlayer
        ld a,(DriveJumpPhase)
        or a
        jr z,JumpGroundPose
        dec a
        jr nz,JumpAfterWindup
        ld a,(DrivePhaseTicks)
        cp 4                    ; $692c selects pose 9 for the last four ticks
        jr c,JumpRaisedPose
JumpGroundPose:
        ld a,(DriveNoseUp)
        or a
        jr z,JumpFlatPose
JumpRaisedPose:
        ld hl,SteerRaised
        ld de,SteerRaisedWings
        jr JumpGroundEquipment
JumpFlatPose:
        ld hl,SteerGround
        ld de,SteerWings
JumpGroundEquipment:
        ld a,(DriveJumpLimit)
        cp 72
        jr nz,SteerLookup
        ex de,hl
SteerLookup:
        ld a,(DriveShowHeading)
        rrca                     ; ShotVectors stride 4, pose pointers stride 2
        jr JumpOffset
JumpAfterWindup:
        dec a
        jr nz,JumpLookup
        ld a,(DriveJumpHeight)
        or a
        jr z,JumpRaisedPose     ; final wind-up tick just entered the rise state
JumpLookup:
        ld a,(DriveJumpLimit)
        cp 72
        ld hl,JumpIndexNormal
        jr nz,JumpSelect
        ld hl,JumpIndexHigh
JumpSelect:
        ld a,(DriveJumpHeight)
        add a,a
JumpOffset:
        ld e,a
        ld d,0
        add hl,de
        ld e,(hl)
        inc hl
        ld d,(hl)
        ex de,hl
JumpDraw:
        ld b,(hl)
        inc hl
        ld a,(hl)
        inc hl
        ld (JumpWanted),a
        push ix
        pop de                  ; DE writes four consecutive SAT bytes per piece
        ld a,(PlayerX)
        add a,8
        ld c,a
JumpEmitPart:
        ld a,(hl)
        inc hl
        add a,PlayerY-1
        ld (de),a
        inc de
        ld a,(hl)
        inc hl
        ld (de),a
        inc de
        ld a,(hl)
        inc hl
        or a
        jp m,JumpNegativeOffset
        add a,c
        ld (de),a
        inc de
        ld a,040h
        adc a,0                 ; positive dx crossing X=255
        jr JumpAttribute
JumpNegativeOffset:
        add a,c
        ld (de),a
        inc de
        ld a,043h
        adc a,0
        and 043h                ; negative X uses bits 9..8 = 3
JumpAttribute:
        ld (de),a
        inc de
        djnz JumpEmitPart
        push de
        pop ix
        ret
