; Contactos de vehículos y respuesta de terreno. Resolución de velocidad 1/16 px.
; +0200/-0200 y el amortiguamiento 0010 del 68000 equivalen a +/-32 y 1 aquí.
ReturnTicks    equ 99         ; divisors 30..128 inclusive, $8D66/$8D7E
ReturnFlash    equ 0c153h     ; post-landing immunity blinks only after a wreck
WreckKind      equ 0c154h     ; 6 explosion, 7 water, 8 fire in the 68000 record
ReturnWorldX   equ 0c155h     ; landing centre, $FFFF until a pan is needed
ReturnSearchRows equ 0c157h
SlideDirection equ 0c158h     ; signed step when the lane is outside the viewport
PlayerBlast    equ 0c140h
PlayerImpulse  equ 0c141h
PlayerRemainder equ 0c142h
TouchDelay     equ 0c143h
BlastTicks     equ 0c144h
BlastX         equ 0c145h
BlastY         equ 0c146h
ImpactId       equ 0c147h
ImpactBaseX    equ 0c148h
ImpactCarY     equ 0c149h
ImpactFinalX   equ 0c14ah
ImpactLastSafe equ 0c14bh
ImpactLaneX    equ 0c14ch
ImpactFaceLine equ 0c14dh
ImpactFaceY    equ 0c14fh
ImpactFaceSide equ 0c150h
ImpactLaneHasFaces equ 0c151h
ImpactMaterial equ 0c152h
ImpactFaceCache equ 0e900h    ; one decoded 768-pixel scanline during lane search
ImpactDx       equ 0c600h     ; signed offsets from the captured trajectories
ImpactVel      equ 0c700h
ImpactFrac     equ 0c800h
ImpactDead     equ 0ca00h

ImpactReset:
        xor a
        ld (ReturnFlash),a
        ld (SlideDirection),a
        ld hl,PlayerBlast
        ld (hl),a
        ld de,PlayerBlast+1
        ld bc,11
        ldir
        ld hl,ImpactDx
        ld (hl),a
        ld de,ImpactDx+1
        ld bc,0500h-1
        ldir
        ld a,(PlayerX)
        ld (ImpactLastSafe),a
        ret

; C = signed Q4.4 velocity, A = fractional position. Returns B = signed
; integer displacement, A = remainder, C = velocity for the following tick.
ImpactIntegrate:
        add a,c
        ld b,a
        and 15
        sra b
        sra b
        sra b
        sra b
        inc c
        dec c
        ret z
        bit 7,c
        jr nz,ImpactDecayNegative
        dec c
        ret
ImpactDecayNegative:
        inc c
        ret

ImpactStep:
        ld hl,TouchDelay
        ld a,(hl)
        or a
        jr z,ImpactAnimate
        dec (hl)
ImpactAnimate:
        ld hl,BlastTicks
        ld a,(hl)
        or a
        jr z,ImpactPlayer
        dec (hl)
        ld a,(PlayerBlast)
        or a
        jr nz,ImpactPlayer
        ; Traffic stores tops in -28..227. Bias the coordinate before
        ; scrolling: zero crossing at the top is valid, 212 at the foot
        ; of the picture retires both rows before the P1 Y byte wraps.
        ld a,(BlastY)
        add a,60-GameShift
        cp 212+60-GameShift
        jr nc,ImpactRetireBlast
        ld hl,Rate
        add a,(hl)
        cp 212+60-GameShift
        jr nc,ImpactRetireBlast
        sub 60-GameShift
        ld (BlastY),a
        jr ImpactPlayer
ImpactRetireBlast:
        xor a
        ld (BlastTicks),a
ImpactPlayer:
        ld hl,PlayerBlast
        ld a,(hl)
        or a
        jr z,ImpactMotion
        dec (hl)
        xor a
        ld (Rate),a
        ld (DriveSpeed),a
        ld (DriveSpeed+1),a
        ld a,(PlayerBlast)
        cp ReturnTicks
        jr z,ImpactReturnStart
        or a
        ret nz
        ld a,1
        ld (ReturnFlash),a
        ld a,129                 ; TrafficStep consumes one tick before drawing
        ld (Cooldown),a
        ret
ImpactReturnStart:
        ld a,ActorLogicBank
        ld (BankReg),a
        jp ReturnFindLanding
ReturnVisibleLane:
        call ImpactFindLane
        push af
        ld a,ActorLogicBank
        ld (BankReg),a
        pop af
        ret
ImpactMotion:
        ld a,(PlayerImpulse)
        ld c,a
        ld a,(PlayerRemainder)
        call ImpactIntegrate
        ld (PlayerRemainder),a
        ld a,c
        ld (PlayerImpulse),a
        ld a,(PlayerX)
        add a,b
        cp 8
        jr nc,ImpactClampRight
        ld a,8
ImpactClampRight:
        cp 234
        jr c,ImpactStorePosition
        ld a,233
ImpactStorePosition:
        ld (PlayerX),a
        ld a,(Stage)
        cp 3
        call z,CliffDriver
        ld a,(PlayerX)
        ld e,a
        ld d,PlayerY
        ld a,(DriveAirborne)
        ld b,a
        ld a,(Cooldown)
        or b
        ret nz
        call ImpactFlanks
        jp c,ImpactCrashPlayer
        or a
        jr z,ImpactCheckGround
        call AudioFlank
        ld a,e
        ld (PlayerX),a
        ld (ImpactLastSafe),a
        xor a
        ld (PlayerImpulse),a
        ld (PlayerRemainder),a
        ld (DriveXFrac),a
        ret
ImpactCheckGround:
        xor a
        ld (AudioFlankState),a
        call ImpactProbe
        call AudioTerrainStep
        cp 2
        jr z,ImpactSlide
        push af
        xor a
        ld (SlideDirection),a
        pop af
        or a
        jp z,ImpactSafe
        cp 3
        jp z,ImpactCrashGround
        ; Native $83D8/$83E6/$83F4/$8434. Lateral impulses use Q4.4.
        ld a,(ImpactMaterial)
        cp 3
        jr z,ImpactRough
        ld de,2
        cp 2
        jr nz,ImpactFriction
        ld e,6
ImpactFriction:
        ld hl,(DriveSpeed)
        or a
        sbc hl,de
        jr nc,ImpactSetFriction
        ld hl,0
ImpactSetFriction:
        ld (DriveSpeed),hl
        ld a,(ImpactMaterial)
        cp 4
        jr nz,ImpactSoftSafe
        ld a,h
        or a
        jr z,ImpactSoftSafe
        ld a,(Frames)
        and 7
        ld hl,ImpactVergeKicks
        jr ImpactKick
ImpactRough:
        ld a,(DriveSpeed+1)
        cp 2
        jr c,ImpactSoftSafe
        ld a,(PlayerImpulse)
        or a
        jr nz,ImpactSoftSafe
        ld a,(Frames)
        and 3
        ld hl,ImpactRoughKicks
ImpactKick:
        ld e,a
        ld d,0
        add hl,de
        ld a,(hl)
        ld (PlayerImpulse),a
ImpactSoftSafe:
        ld a,(PlayerX)
        ld (ImpactLastSafe),a
        ret
ImpactVergeKicks: db 16,-16,12,8,-8,-12,4,-4
ImpactRoughKicks: db 24,-24,32,-32

ImpactSlide:
        ; $8468 preserves forward speed and pushes sideways by one pixel.
        ; Use the nearest safe lane to choose the side, without jumping to it.
        ld a,(SlideDirection)
        or a
        jr nz,ImpactSlideBeyondView
        call ImpactFindLane
        jr nc,ImpactSlideBeyondView
        ld a,(PlayerX)
        cp e
        jr z,ImpactSlideStop
        jr c,ImpactSlideRight
        dec a
        dec a
ImpactSlideRight:
        inc a
        ld (PlayerX),a
        jr ImpactSlideStop
ImpactSlideBeyondView:
        ld a,ActorLogicBank
        ld (BankReg),a
        call SlideTowardsRoad
ImpactSlideStop:
        xor a
        ld (PlayerRemainder),a
        ld (PlayerImpulse),a
        ; Keep the half-pixel steering remainder against the 1px push.
        ; Otherwise only the left turn can overcome it at normal speed.
        ld a,(Stage)
        cp 3
        ret z
        xor a
        ld (DriveXFrac),a
        ret
ImpactSafe:
        ld a,(PlayerX)
        ld (ImpactLastSafe),a
        ret
ImpactCrashPlayer:
        call AudioPlayerWreck
        ld bc,6*256+40           ; $6CBC, four explosion frames
        jr ImpactResetPlayer
ImpactCrashGround:
        ld a,(ImpactMaterial)
        cp 9
        jr z,ImpactCheckWater
        cp 10
        jr nz,ImpactCrashPlayer
        call AudioPlayerBurn
        ld bc,8*256+85           ; $6DEC, five poses of 17 ticks
        jr ImpactResetPlayer
ImpactCheckWater:
        ; $82C0-$8318 selects the lowest material at the four points
        ; around the chassis. A wet centre alone does not sink the car.
        ld a,4
        call ImpactCheckWaterPoint
        jp c,ImpactSafe
        ld a,12
        call ImpactCheckWaterPoint
        jp c,ImpactSafe
        ld d,PlayerY-8
        ld a,8
        call ImpactCheckWaterPoint
        jp c,ImpactSafe
        ld d,PlayerY+8
        ld a,8
        call ImpactCheckWaterPoint
        jp c,ImpactSafe
        jp FindDryWaterLane
ImpactCheckWaterPoint:
        push de
        call ImpactMaterialPoint
        pop de
        cp 9
        ret
ImpactCrashWater:
        call AudioWater
        ld bc,7*256+27           ; $6D56, three splashes of nine ticks
ImpactResetPlayer:
        push bc
        call PickLoseGear
        call DriveReset
        pop bc
        ld a,b
        ld (WreckKind),a
        ld a,c
        add a,ReturnTicks+3
        ld (PlayerBlast),a
        xor a
        ld (ReturnSearchRows),a
        ld (SlideDirection),a
        dec a
        ld (ReturnWorldX),a
        ld (ReturnWorldX+1),a
        inc a
        ld (JumpWanted),a
        ld (ReturnFlash),a
        ld a,b
        cp 6
        ld a,0
        jr nz,ImpactSaveBlast
        ld a,40
ImpactSaveBlast:
        ld (BlastTicks),a
        ld a,(PlayerX)
        sub 8
        ld (BlastX),a
        ld a,PlayerY-16
        ld (BlastY),a
        xor a
        ld (PlayerImpulse),a
        ld (Rate),a
        ld (DriveSpeed),a
        ld (DriveSpeed+1),a
        ret

; E = search origin, D = Y. Carry means E holds a drivable position.
; With no safe lane, return the centre fallback and clear carry.
ImpactFindLane:
        ld a,e
        ld (ImpactLaneX),a
        ; Every candidate is on the same scan line. Locate its sparse face
        ; list once for the entire search and skip it entirely on empty rows.
        call ImpactFaceRow
        jr z,ImpactLaneReady
        call ImpactCacheFaceRow
        ld a,1
ImpactLaneReady:
        ld (ImpactLaneHasFaces),a
        ld b,0
ImpactLaneLoop:
        ld a,(ImpactLaneX)
        add a,b
        jr c,ImpactTryLeft
        cp 234
        jr nc,ImpactTryLeft
        ld e,a
        push bc
        call ImpactLaneSurface
        pop bc
        cp 2
        ret c
ImpactTryLeft:
        ld a,(ImpactLaneX)
        sub b
        jr c,ImpactWiden
        cp 8
        jr c,ImpactWiden
        ld e,a
        push bc
        call ImpactLaneSurface
        pop bc
        cp 2
        ret c
ImpactWiden:
        ld a,b
        cp 8
        jr nc,ImpactCellSearch
        inc b
        jr ImpactLaneLoop
ImpactCellSearch:
        add a,8
        ld b,a
        jr nc,ImpactLaneLoop
        ld e,120
        or a
        ret

ImpactLaneSurface:
        call ImpactProbe
        cp 2
        ret nc
        ld a,(ImpactLaneHasFaces)
        or a
        ret z
        call ImpactFacePair
        or a
        ret z
        ld a,3
        ret

; E=chassis left X, D=centre Y. Return the response class and preserve DE.
ImpactProbe:
        push de
        ld a,8
        call ImpactMaterialPoint
        ld (ImpactMaterial),a
        ld e,a
        ld d,0
        ld hl,ImpactClasses
        add hl,de
        ld a,(hl)
        pop de
        ret

; A = horizontal offset from the chassis left, D = screen Y, E = chassis X.
ImpactMaterialPoint:
        call ImpactWorldX
        ld a,207+GameShift
        sub d
        ld e,a
        ld d,0
        ld hl,(Distance)
        add hl,de
        jp WorldMaterial

; A is a point relative to the chassis left. Return its full world X in BC.
ImpactWorldX:
        ld bc,(CameraWorld)
        add a,e
        jr nc,ImpactWorldNoCarry
        inc b
ImpactWorldNoCarry:
        add a,c
        ld c,a
        ret nc
        inc b
        ret

; BC = world X, HL = world Y. A = material from the two native pixel masks.
; Ground contains row pointers, 24 block indices per row (8 in the tunnel)
; and 4x4 blocks at $B000. Uniform tiles return their value immediately.
WorldMaterial:
        ld a,(Stage)
        cp 2
        jr nz,WorldMaterialBounds
        ld b,0
WorldMaterialBounds:
        ld a,b
        cp 3
        jr nc,WorldMaterialOutside
        ; Actor look-ahead may run beyond or behind the actual course.
        push hl
        ld de,(CourseLength)
        inc d                    ; +256px of geometry past the gate
        or a
        sbc hl,de
        pop hl
        jr c,WorldMaterialRow
WorldMaterialOutside:
        xor a
        ret
WorldMaterialRow:
        ld a,(CourseGround)
        ld (BankReg),a
        push hl
        ; Compute 2*(world Y / 32).
        ld a,h
        rrca
        rrca
        rrca
        rrca
        ld e,a
        and 15
        or 080h
        ld h,a
        ld a,e
        and 0f0h
        ld e,a
        ld a,l
        rrca
        rrca
        rrca
        rrca
        and 00eh
        or e
        ld l,a
        ld e,(hl)
        inc hl
        ld d,(hl)
        ; Add world X / 32 to the pointer.
        ld a,b
        rlca
        rlca
        rlca
        ld h,a
        ld a,c
        rlca
        rlca
        rlca
        and 7
        or h
        ld l,a
        ld h,0
        add hl,de
        ld a,(hl)
        ; Block is aligned at $B000 + 16 * index.
        rlca
        rlca
        rlca
        rlca
        ld l,a
        and 15
        or 0b0h
        ld h,a
        ld a,l
        and 0f0h
        ld l,a
        pop de                  ; E = low byte of world Y
        ld a,e
        rrca
        and 12
        or l
        ld l,a
        ld a,c
        rrca
        rrca
        rrca
        and 3
        or l
        ld l,a
        ld a,(hl)
        cp 16
        ret c
        ; Mixed cell. Address its 8x8 values using both sub-tile coordinates.
        ld h,a
        ld l,0
        srl h
        rr l
        srl h
        rr l
        set 7,h
        ld a,e
        and 7
        rlca
        rlca
        rlca
        or l
        ld l,a
        ld a,c
        and 7
        or l
        ld l,a
        ld a,(CourseGround)
        inc a
        ld (BankReg),a
        ld a,(hl)
        ret

; Input A=stable track ID, E=x, D=top. Output carry=hidden, E=adjusted x.
ImpactCar:
        push bc
        push hl
        ld (ImpactId),a
        ld l,a
        ld a,e
        ld (ImpactBaseX),a
        ld a,d
        ld (ImpactCarY),a
        ; Stage-local actor IDs are unique. The common unperturbed case
        ; needs neither integration nor a second terrain query.
        ld h,ImpactVel/256
        ld c,(hl)
        ld h,ImpactDx/256
        ld a,(hl)
        or c
        jr nz,ImpactCarMotion
        ld a,e
        ld (ImpactFinalX),a
        jp ImpactTestCar
ImpactCarMotion:
        ld h,ImpactFrac/256
        ld a,(hl)
        call ImpactIntegrate
        ld (hl),a
        ld h,ImpactVel/256
        ld (hl),c
        ld h,ImpactDx/256
        ld a,(hl)
        add a,b
        jp m,ImpactBoundNegativeOffset
        cp 81
        jr c,ImpactBoundOffset
        ld a,80
        jr ImpactBoundOffset
ImpactBoundNegativeOffset:
        cp -80
        jr nc,ImpactBoundOffset
        ld a,-80
ImpactBoundOffset:
        ld (hl),a
        ld c,a
        ld a,(ImpactBaseX)
        add a,c
        bit 7,c
        jr nz,ImpactBoundCarLeft
        jr nc,ImpactCarPosition
        ld a,255
        jr ImpactCarPosition
ImpactBoundCarLeft:
        jr c,ImpactCarPosition
        xor a
ImpactCarPosition:
        ld e,a
        ld (ImpactFinalX),a
        ; Only displaced opponents can be driven out of their recorded lane.
        ld a,c
        or a
        jr z,ImpactTestCar
        ld a,(ImpactCarY)
        cp 188
        jr nc,ImpactTestCar
        add a,16
        ld d,a
        call ImpactFlanks
        jp c,ImpactOpponentCrash
        or a
        jr nz,ImpactRivalSlide
        call ImpactProbe
        cp 3
        jp z,ImpactOpponentCrash
        cp 2
        jr nz,ImpactTestCar
        ; Slide along the closest drivable lane, storing its displacement
        ; against the moving recorded trajectory for the following tick.
        call ImpactFindLane
ImpactRivalSlide:
        ld a,(ImpactId)
        ld l,a
        ld h,ImpactVel/256
        ld (hl),0
        ld a,e
        ld (ImpactFinalX),a
        ld hl,ImpactBaseX
        sub (hl)
        ld c,a
        ld a,(ImpactId)
        ld l,a
        ld h,ImpactDx/256
        ld (hl),c
ImpactTestCar:
        ld a,(ImpactCarY)
        ld d,a
        ld a,(PlayerBlast)
        ld c,a
        ld a,(Cooldown)
        or c
        ld c,a
        ld a,(DriveAirborne)
        or c
        ld c,a
        ld a,(TouchDelay)
        or c
        jr nz,ImpactShowCar
        ld a,PlayerY-16
        sub d
        add a,13
        cp 27
        jr nc,ImpactShowCar
        ld a,(PlayerX)
        sub e
        add a,11
        cp 23
        jr nc,ImpactShowCar
        call AudioTouch
        ; The hit on a flank supplies a lateral velocity of +/-$200 in Q8.8.
        ld a,(PlayerX)
        cp e
        ld a,32
        jr nc,ImpactPlayerRight
        neg
ImpactPlayerRight:
        ld (PlayerImpulse),a
        neg
        ld c,a
        ld a,(ImpactId)
        ld l,a
        ld h,ImpactVel/256
        ld (hl),c
        ld a,24
        ld (TouchDelay),a
ImpactShowCar:
        ld a,(ImpactFinalX)
        ld e,a
        or a
        pop hl
        pop bc
        ret
ImpactShotCar:
        push bc
        push hl
ImpactOpponentCrash:
        call StageAwardEnemy
        call ImpactWreckCar
        jr ImpactHideCar
ImpactWreckCar:                 ; scenery-only destruction bypasses the player award
        call AudioExplosion
        call PickDropCar
        ld a,(ImpactId)
        ld l,a
        ld h,ImpactDead/256
        ld (hl),1
        ld a,(PlayerBlast)
        or a
        ret nz
        ld a,40
        ld (BlastTicks),a
        ld a,(ImpactFinalX)
        sub 8
        ld (BlastX),a
        ld a,(ImpactCarY)
        ld (BlastY),a
        ret
ImpactHideCar:
        ld a,(ImpactCarY)
        ld d,a
        pop hl
        pop bc
        scf
        ret

; Four 16x16 quadrants in the same sprite palette as the chassis.
ImpactDraw:
        ld a,(BlastTicks)
        or a
        jr z,ImpactDrawHidden
        ; Native frames 4236..4275 spend 9, 10, 11 and 10 ticks per pose.
        ld c,160
        cp 32
        jr nc,ImpactDrawAt
        ld c,164
        cp 22
        jr nc,ImpactDrawAt
        ld c,168
        cp 11
        jr nc,ImpactDrawAt
        ld c,172
ImpactDrawAt:
        ld a,(BlastX)
        ld e,a
        ld a,(BlastY)
        ld d,a
        add a,60-GameShift
        cp 212+60-GameShift
        jr nc,ImpactDrawHidden
        push ix
        pop hl                    ; four consecutive reserved SAT records
        call ImpactDrawPair
        ld a,d
        add a,16
        ld d,a
ImpactDrawPair:
        ; Both quadrants share Y and priority. The HUD starts on line 204.
        ld a,d
        sub 188
        cp 28
        sbc a,a
        and 020h
        or 040h
        ld b,a
        call ImpactDrawTile
        ld a,e
        add a,16
        ld e,a
        call ImpactDrawTile
        ld a,e
        sub 16
        ld e,a
        ret
ImpactDrawTile:
        ld a,d
        dec a
        ld (hl),a
        inc hl
        ld (hl),c
        inc hl
        inc c
        ld (hl),e
        inc hl
        ld (hl),b
        inc hl
        ret
ImpactDrawHidden:
        ; These four reserved SAT records are filled after all traffic.
        ld a,216
        ld (ix+0),a
        ld (ix+4),a
        ld (ix+8),a
        ld (ix+12),a
        ret

; $823C/$8254: points +/-4 from the centre. A single front-solid flank is
; pushed outward before dispatching the ground material. Both buried = wreck.
; Returns E corrected and A=1 for sliding. D is preserved. Carry means crash.
ImpactFlanks:
        call ImpactFaceRow
        ret z
        call ImpactFacePair
        or a
        ret z
        cp 3
        jr z,ImpactBothFlanks
        ld (ImpactFaceSide),a
        ld b,8
ImpactExpel:
        push bc
        ld a,(ImpactFaceSide)
        dec a
        jr nz,ImpactExpelLeft
        inc e
        jr ImpactExpelProbe
ImpactExpelLeft:
        dec e
ImpactExpelProbe:
        call ImpactFacePair
        pop bc
        or a
        jr z,ImpactExpelled
        djnz ImpactExpel
ImpactExpelled:
        ld a,1
        or a
        ret
ImpactBothFlanks:
        scf
        ret

ImpactFaceRow:
        push de
        ld a,(CourseFace)
        ld (BankReg),a
        ld a,207+GameShift
        sub d
        ld e,a
        ld d,0
        ld hl,(Distance)
        add hl,de
        ld a,l
        and 7
        ld (ImpactFaceY),a
        srl h
        rr l
        srl h
        rr l
        res 0,l
        ld de,08100h
        add hl,de
        ld e,(hl)
        inc hl
        ld d,(hl)
        ld (ImpactFaceLine),de
        ld a,(de)
        inc a
        pop de
        ret

; Decode the sparse list once. Lane candidates then read the same mask
; bytes from RAM even when a material lookup has changed the ROM bank.
ImpactCacheFaceRow:
        push de
        ld hl,ImpactFaceCache
        ld b,96
        xor a
ImpactCacheFaceClear:
        ld (hl),a
        inc l
        djnz ImpactCacheFaceClear
        ld hl,(ImpactFaceLine)
        ld d,ImpactFaceCache/256
ImpactCacheFaceTile:
        ld a,(hl)
        cp 96
        jr nc,ImpactCacheFaceReady
        ld e,a
        inc hl
        ld a,(hl)
        inc hl
        add a,a
        add a,a
        add a,a
        ld b,a
        ld a,(ImpactFaceY)
        add a,b
        ld c,a
        ld b,080h
        ld a,(bc)
        ld (de),a
        jr ImpactCacheFaceTile
ImpactCacheFaceReady:
        ld hl,ImpactFaceCache
        ld (ImpactFaceLine),hl
        pop de
        ret

ImpactFacePair:
        ld a,4
        call ImpactWorldX
        push bc
        call ImpactFacePixel
        pop bc
        push af
        ld a,c
        add a,8
        ld c,a
        jr nc,ImpactRightFace
        inc b
ImpactRightFace:
        call ImpactFacePixel
        add a,a
        ld b,a
        pop af
        add a,b
        ret

ImpactFacePixel:
        ld a,(Stage)
        cp 2
        jr nz,ImpactFaceWorld
        ld b,0
ImpactFaceWorld:
        ld a,b
        cp 3
        jr nc,ImpactFaceMiss
        rrca
        rrca
        rrca
        ld b,a
        ld a,c
        rrca
        rrca
        rrca
        and 31
        or b
        ld b,a
        ld hl,(ImpactFaceLine)
        bit 6,h
        jr nz,ImpactFaceCached
ImpactFaceScan:
        ld a,(hl)
        cp b
        jr z,ImpactFaceShape
        jr nc,ImpactFaceMiss
        inc hl
        inc hl
        jr ImpactFaceScan
ImpactFaceShape:
        inc hl
        ld a,(hl)
        add a,a
        add a,a
        add a,a
        ld l,a
        ld a,(ImpactFaceY)
        add a,l
        ld l,a
        ld h,080h
        ld b,(hl)
        jr ImpactFaceBit
ImpactFaceCached:
        ld l,b
        ld b,(hl)
ImpactFaceBit:
        ld a,c
        and 7
        add a,ImpactBits%256
        ld l,a
        ld a,ImpactBits/256
        adc a,0
        ld h,a
        ld a,(hl)
        and b
        ret z
        ld a,1
        ret
ImpactFaceMiss:
        xor a
        ret

ImpactClasses: db 0,1,1,1,1,2,0,0,3,3,3,3,0,0,3,0

ImpactBits:
        db 1,2,4,8,16,32,64,128
