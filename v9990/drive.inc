; City Bomber, set World, joystick mode. Speed and steering use 8 fractional bits.
; Called once per VBlank. DriveReset preserves the initial PlayerX set by caller.
DriveSpeed      equ 0c100h      ; word, 8.8 vertical velocity
DriveScrollFrac equ 0c102h
DriveXFrac      equ 0c103h
DriveMaxRate    equ 0c104h      ; 6 normally, 8 with speed pickup
DriveJumpPhase  equ 0c105h      ; ground / anticipation / rise / fall / recovery
DrivePhaseTicks equ 0c106h
DriveJumpHeight equ 0c107h
DriveAirborne   equ 0c108h      ; nonzero while wheels are above ground
DriveJumpVel    equ 0c109h      ; word, mirrors the player's +$3c field
DriveJumpLimit  equ 0c10bh      ; 16 normal, 72 with high-jump pickup
DriveNoseUp     equ 0c10ch      ; ground pose 9 shortens the next jump wind-up
DriveSpin       equ 0c10dh      ; state 5: 2 on contact, 1 while decelerating
DriveImpulseY   equ 0c10eh      ; signed Q8.8 low byte from the contact table at $875A
DriveShowHeading equ 0c10fh     ; visible this tick, same units as ShotVectors
DriveNextHeading equ 0c11bh     ; previous movement supplies the next SAT pose
DriveReset:
        xor a
        ld hl,DriveSpeed
        ld (hl),a
        ld de,DriveSpeed+1
        ld bc,DriveShowHeading-DriveSpeed
        ldir
        ld (DriveNextHeading),a
        ld (Rate),a
        ld a,6
        ld (DriveMaxRate),a
        ld a,16
        ld (DriveJumpLimit),a
        jp FreewayPlayerReset

DriveStep:
        call FreewayPlayerPrepare
        ld a,(DriveNextHeading)
        ld (DriveShowHeading),a
        ld a,(DriveSpin)
        or a
        jr z,DriveReadHeading
        dec a
        jr z,DriveReadSpeed
        ; $6BB8 initializes the skid without advancing or turning this tick.
        ld (DriveSpin),a
        xor a
        ld (Rate),a
        ret
DriveReadHeading:
        ld a,(Keys)
        and 090h
        call nz,DriveHeading
        ld (DriveNextHeading),a
DriveReadSpeed:
        ld hl,(DriveSpeed)
        ld a,h
        or l
        jr z,DriveInputs
        ; $6fa6: +/- 0x180 per tick. $6ed4 halves the step in jump state.
        ld de,0180h
        ld a,(DriveMaxRate)
        cp 8
        jr nz,DriveSteerAir
        sla e
        rl d
DriveSteerAir:
        ld a,(DriveJumpPhase)
        or a
        jr z,DriveSteer
        srl d
        rr e
DriveSteer:
        ld a,(Keys)
        and 090h
        cp 010h
        jr z,DriveLeft
        cp 080h
        jr nz,DriveInputs
        call DriveLoadX
        add hl,de
        ld a,h
        cp 216
        jr c,DriveStoreX
        ld hl,0d7ffh
        jr DriveStoreX
DriveLeft:
        call DriveLoadX
        or a
        sbc hl,de
        ld a,h
        cp 24
        jr nc,DriveStoreX
        ld hl,01800h
DriveStoreX:
        ld a,h
        ld (PlayerX),a
        ld a,l
        ld (DriveXFrac),a
DriveInputs:
        ; Integrate this tick using the previous velocity, as at $66ac / $6fce.
        ld hl,(DriveSpeed)
        ld a,(DriveImpulseY)
        or a
        call nz,DriveForwardImpulse
        ld a,(DriveScrollFrac)
        add a,l
        ld (DriveScrollFrac),a
        ld a,h
        adc a,0
        ld (Rate),a
        ld a,(DriveSpin)
        or a
        jr z,DriveCheckJump
        ; $6BFC reduces the longitudinal drive by $20 per tick until rest.
        ; Steering and the current frame's scroll have already been applied.
        ld de,32
        or a
        sbc hl,de
        jr nc,DriveSpinStore
        xor a
        ld (DriveSpin),a
        ld hl,0
DriveSpinStore:
        ld (DriveSpeed),hl
        ; $6C1A uses speed bits 8..5 for the sixteen SAT headings.
        ld a,h
        rrca
        ld a,l
        rra
        rrca
        rrca
        and 03ch
        ld (DriveNextHeading),a
        ret
; $6EE2/$6F56 add an impact to the speed and reduce its magnitude by 16.
DriveForwardImpulse:
        ld e,a
        add a,a
        sbc a,a
        ld d,a
        add hl,de
        ld a,e
        bit 7,e
        jr z,DriveForwardDecay
        add a,16
        jr DriveForwardClamp
DriveForwardDecay:
        sub 16
DriveForwardClamp:
        ld (DriveImpulseY),a
        bit 7,h
        jr z,DriveForwardLimit
        ld hl,0
DriveForwardLimit:
        ld a,(DriveMaxRate)
        ld e,a
        ld a,h
        cp e
        jr c,DriveForwardSave
        ld h,e
        ld l,0
DriveForwardSave:
        ld (DriveSpeed),hl
        ret
DriveCheckJump:
        ld a,(DriveJumpPhase)
        or a
        jp nz,DriveJumpInput
        ld a,h
        or l
        jr z,DriveSpeedKeys
        ld a,(Pressed)
        bit 0,a
        jr z,DriveSpeedKeys
        ld a,1
        ld (DriveJumpPhase),a
        ld a,(DriveNoseUp)
        or a
        ld a,8
        jr z,DriveStartJump
        ld a,5                  ; $68fc: one tick to keep pose 9, four before rise
DriveStartJump:
        ld (DrivePhaseTicks),a
        ret
DriveSpeedKeys:
        ; $6766-$677c: pose 9 requires actual acceleration and new speed >= 4.
        ; Holding the accelerator at the limit drops this pose on the next tick.
        push hl
        call DriveGroundSpeed
        pop de
        ld hl,(DriveSpeed)
        or a
        sbc hl,de
        ld a,0
        jr c,DriveSaveNose
        jr z,DriveSaveNose
        ld a,(DriveSpeed+1)
        cp 4
        ld a,0
        jr c,DriveSaveNose
        inc a
DriveSaveNose:
        ld (DriveNoseUp),a
        ret
DriveGroundSpeed:
        ; Up/down alter speed by 1/32 px/frame. Releasing both holds speed.
        ld a,(Keys)
        bit 3,a
        jr nz,DriveBrake
DriveThrottle:
        bit 5,a
        jr z,DriveSlow
        ld de,8
        add hl,de
        ld a,(DriveMaxRate)
        cp h
        jr c,DriveCap
        jr nz,DriveSaveSpeed
DriveCap:
        ld h,a
        ld l,0
        jr DriveSaveSpeed
DriveSlow:
        bit 6,a
        ret z
        ld de,8
        jr DriveDecelerate
DriveBrake:
        ld a,h
        or l
        jr z,DriveBrakeStep
        ld a,(Pressed)
        bit 3,a
        call nz,AudioBrake
DriveBrakeStep:
        ld de,16
DriveDecelerate:
        or a
        sbc hl,de
        jr nc,DriveSaveSpeed
        ld hl,0
DriveSaveSpeed:
        ld (DriveSpeed),hl
        ret
DriveLoadX:
        ld a,(DriveXFrac)
        ld l,a
        ld a,(PlayerX)
        ld h,a
        ret

DriveJumpInput:
        ; $68a8 tests the high-jump pickup before dispatching $702c.
        ld a,(DriveJumpLimit)
        cp 72
        call z,DriveAirSpeed
        ld a,(DriveJumpPhase)
DriveJumpTick:
        cp 2
        jr z,DriveRise
        cp 3
        jr z,DriveFall
        ld hl,DrivePhaseTicks
        dec (hl)
        ret nz
        cp 4
        jp z,DriveGround
        ld hl,0400h
        ld (DriveJumpVel),hl
        ld a,2
        ld (DriveJumpPhase),a
        jp AudioJump             ; $6944, when the wheels start to rise
DriveRise:
        ld hl,(DriveJumpVel)
        dec hl
        dec hl
        ld (DriveJumpVel),hl
        ld a,(DriveJumpHeight)
        add a,h
        ld b,a
        ld a,(DriveJumpLimit)
        cp b
        jr c,DriveApex
        jr z,DriveApex
        ld a,b
        jr DriveLift
DriveApex:
        ld hl,0
        ld (DriveJumpVel),hl
        ld a,3
        ld (DriveJumpPhase),a
        ld a,(DriveJumpLimit)
DriveLift:
        ld (DriveJumpHeight),a
        call FreewayPlayerRise
        ld a,1
        ld (DriveAirborne),a
        ret
DriveFall:
        ld a,(Stage)
        cp 2
        jp z,FreewayPlayerFall
        ld hl,(DriveJumpVel)
        ld de,16
        add hl,de
        ld (DriveJumpVel),hl
        ld a,(DriveJumpHeight)
        sub h
        jr c,DriveLand
        ld (DriveJumpHeight),a
        or a
        ret nz
        ld (DriveAirborne),a
        ret
DriveLand:
        call AudioLand
        xor a
        ld (DriveAirborne),a
        ld (DriveJumpHeight),a
        ld a,4
        ld (DriveJumpPhase),a
        ld a,12
        ld (DrivePhaseTicks),a
        ret
DriveAirSpeed:
        ld a,(Keys)
        bit 5,a
        jp nz,DriveThrottle
        bit 6,a
        jp nz,DriveSlow
        bit 3,a
        jp nz,DriveBrake
        ret
DriveGround:
        xor a
        ld (DriveJumpPhase),a
        inc a                   ; $69e4-$6a14 leaves recovery in pose 9
        ld (DriveNoseUp),a
        ret
