; Banked stage-four volcanic actors, original $DA58..$DE70.
; Per slot: state, Y(frac,lo,hi), X(frac,lo,hi), VY16, VX16,
; vertical velocity, zoom, direction, timer, animation counter, shape,
; rolling family, rest high timer. Turrets use the same pool as the projectiles.
VolcSlots equ 0d200h
VolcStride equ 20
VolcNext equ VolcSlots+20*VolcStride
VolcSheet equ VolcNext+2
VolcAirPattern equ VolcSheet+1
VolcVentBits equ VolcAirPattern+1
VolcEvent equ VolcVentBits+1
VolcRockLeft equ VolcEvent+2
VolcX equ VolcRockLeft+1
VolcY equ VolcX+2
VolcFlags equ VolcY+2
VolcLavaTicks equ VolcFlags+1   ; reset with VolcSlots, first shade at D=$6100
VolcRockQuota equ VolcLavaTicks+1
VolcEnd equ VolcRockQuota+1

; $166EE..$16784: eight steps of four game ticks each. One contiguous
; group of 11 RGB triples serves both the road and the vent sprites.
; Called early in Present, before the SAT/HUD. If retrace has expired,
; retry the same step next time instead of writing during active scan.
VolcPalette:
        and 01ch
        rrca
        rrca
        ld l,a
        ld h,0
        ld e,a
        ld d,h
        repeat 5
        add hl,hl
        endrepeat
        add hl,de               ; step * 33
        ld de,VolcColors
        add hl,de
        in a,(065h)
        bit 6,a
        jr z,VolcPaletteRetry
        ld a,14
        out (RegSelect),a
        ld a,5*4                ; R14 addresses four slots per RGB triple
        out (RegData),a
        ld bc,02161h
        otir
        ret
VolcPaletteRetry:
        ld hl,VolcLavaTicks
        dec (hl)
        ret
VolcColors: incbin "lava.bin"

; $161CC -> state 1 ($1624C). A car can be born on lava, before its
; sprite enters the viewport. Keep the wreck at its world position until
; the shared blast renderer can take over. Never publish a collision box.
VolcTrafficLava:
        ld a,(Stage)
        cp 3
        jr nz,VolcNormalTyre
        ld l,(ix+0)
        ld h,ImpactDx/256
        ld a,(hl)
        or a                    ; ImpactCar checks the displaced position
        jr nz,VolcNormalTyre
        ld (iy+0),0
        ld a,(ix+16)            ; speed order 0/33, then bit 7 + blast life
        bit 7,a
        jr nz,VolcWreckAge
        ld a,128+41
VolcWreckAge:
        dec a
        ld (ix+16),a
        and 127
        jr z,VolcWreckRetire
        ld c,a
        ld hl,(EnemyProjectionY)
        ld e,(ix+5)
        ld d,(ix+6)
        or a
        sbc hl,de
        jr c,VolcWreckHidden
        ld a,h
        or a
        jr nz,VolcWreckRetire
        ld a,l
        cp 212+60-GameShift
        jr nc,VolcWreckRetire
        ld a,(PlayerBlast)
        or a
        jr nz,VolcWreckRetire
        ld a,l
        sub 60-GameShift
        ld d,a
        ld a,(CameraWorld)
        ld b,a
        ld a,(ix+2)
        sub b
        sub 16
        cp 225                  ; keep both 16px columns inside the viewport
        jr nc,VolcWreckRetire
        ld (BlastX),a
        ld a,d
        ld (BlastY),a
        ld a,c
        ld (BlastTicks),a
        call AudioExplosion
VolcWreckRetire:
        ld (ix+0),0
VolcWreckHidden:
        ld a,4
        ret
VolcNormalTyre:
        ld a,3
        ret

VolcTick:
        push iy
        call VolcEventTick
        ld hl,(Distance)
        ld de,207+GameShift
        add hl,de
        ld (VolcOrigin),hl
        ; Visibility includes an eight-pixel advance margin. Last tick's
        ; mouth set therefore selects the right sheet before a mouth enters.
        ld a,(VolcVentBits)
        add a,a
        add a,6
        ld (VolcSheet),a
        ld a,(VolcVentBits)
        rrca
        rrca
        rrca                       ; 32 pattern lookups per sheet
        ld e,a
        ld d,0
        ld hl,VolcPatterns
        add hl,de
        ld (VolcPatternBase),hl
        inc hl
        inc hl
        inc hl
        ld a,(hl)
        ld (VolcAirPattern),a
        xor a
        ld (VolcVentBits),a
        ; Fixed slot addresses avoid advancing IY and saving the loop
        ; counter around every update. Keep ascending order: a newly born
        ; rock may still have its first turn in this very tick.
        macro UpdateVolcSlot slot
        ld a,(VolcSlots + slot * VolcStride)
        or a
        jr z,.skip
        ld iy,VolcSlots + slot * VolcStride
        call VolcUpdateOne
.skip:
        endmacro
        UpdateVolcSlot 0
        UpdateVolcSlot 1
        UpdateVolcSlot 2
        UpdateVolcSlot 3
        UpdateVolcSlot 4
        UpdateVolcSlot 5
        UpdateVolcSlot 6
        UpdateVolcSlot 7
        UpdateVolcSlot 8
        UpdateVolcSlot 9
        UpdateVolcSlot 10
        UpdateVolcSlot 11
        UpdateVolcSlot 12
        UpdateVolcSlot 13
        UpdateVolcSlot 14
        UpdateVolcSlot 15
        UpdateVolcSlot 16
        UpdateVolcSlot 17
        UpdateVolcSlot 18
        UpdateVolcSlot 19
        pop iy
        ret

VolcEventTick:
        ld hl,(VolcNext)
        ld e,(hl)
        inc hl
        ld d,(hl)
        inc hl
        push hl
        ld hl,(Distance)
        ld bc,336
        add hl,bc
        or a
        sbc hl,de
        pop hl
        ret c
        ld (VolcEvent),hl          ; points to X, then width and direction
        ld bc,4
        add hl,bc
        ld (VolcNext),hl
        call VolcFree
        ret c
        call VolcEmitterAt
        ld a,(iy+0)
        cp 2
        ret nz
        push iy
        call VolcFree
        jr nc,VolcDouble
        pop iy
        ld (iy+0),0                ; original requires room for both halves
        ret
VolcDouble:
        call VolcEmitterAt
        ld (iy+0),3
        ld (iy+17),2
        ld l,(iy+5)
        ld h,(iy+6)
        ld de,32
        add hl,de
        ld (iy+5),l
        ld (iy+6),h
        pop iy
        ret
VolcEmitterAt:
        ld hl,(VolcEvent)
        ld a,(hl)
        ld (iy+5),a
        inc hl
        ld a,(hl)
        ld (iy+6),a
        inc hl
        ld a,(hl)
        ld (iy+17),a
        inc a
        ld (iy+0),a
        inc hl
        ld a,(hl)
        ld (iy+14),a
        ld hl,(VolcEvent)
        dec hl
        ld a,(hl)
        ld (iy+3),a
        dec hl
        ld a,(hl)
        ld (iy+2),a
        ret
VolcFree:
        ld hl,VolcSlots
        ld de,VolcStride
        ld b,5
VolcFindSlot:
        repeat 4
        ld a,(hl)
        or a
        jr z,VolcClearSlot
        add hl,de
        endrepeat
        djnz VolcFindSlot
        scf
        ret
VolcClearSlot:
        push hl
        pop iy
        add hl,de
        ld (VolcSatStack),sp
        ld sp,hl
        ld hl,0
        repeat 10
        push hl
        endrepeat
        ld sp,(VolcSatStack)
        or a
        ret

VolcUpdateOne:
        ld l,(iy+2)
        ld h,(iy+3)
        ld de,(Distance)
        or a
        sbc hl,de
        jr c,VolcRetire
        call VolcDispatch
        ld a,(iy+0)
        or a
        ret z
        jp VolcDraw
VolcRetire:
        ld (iy+0),0
        ret
VolcDispatch:
        cp 4
        jp nc,VolcProjectile
        cp 3
        ret z
        ld a,(iy+15)
        or a
        jr z,VolcErupt
        dec (iy+15)
        ret
VolcErupt:
        ld a,(iy+16)
        inc (iy+16)
        and 3
        add a,a
        ld e,a
        ld d,0
        ld hl,VolcLaunchCycle
        add hl,de
        ld a,(hl)
        ld (iy+15),a
        inc hl
        ld a,(hl)
        ld (VolcRockLeft),a
        call AudioExplosion         ; each burst queues $29 at $DC38
VolcRockBirth:
        ld a,(BootCpuMode)
        or a
        jr nz,VolcTryRock
        ld hl,VolcRockQuota
        inc (hl)
        ld a,(hl)
        and 3
        jr z,VolcNextRock       ; on Z80 omit one in four launch attempts
VolcTryRock:
        push iy
        call VolcFree
        pop hl                      ; HL = emitter even if pool is full
        jr nc,VolcHaveSlot
        push hl
        pop iy
        ret
VolcHaveSlot:
        push hl
        inc hl
        push iy
        pop de
        inc de
        ld bc,6                     ; both Q16.8 world coordinates
        ldir
        pop hl
        push hl
        ld a,(hl)
        cp 2
        jr nz,VolcInitRock
        ld l,(iy+5)
        ld h,(iy+6)
        ld de,16
        add hl,de
        ld (iy+5),l
        ld (iy+6),h
VolcInitRock:
        pop hl
        push hl
        ld de,14
        add hl,de
        ld a,(hl)
        add a,a
        add a,(hl)
        ld hl,VolcRockLeft
        add a,(hl)
        dec a
        ld e,a
        ld d,0
        ld hl,VolcDirections
        add hl,de
        ld a,(hl)
        ld (iy+14),a
        ld (iy+0),9               ; $DCCE initializes on this actor's first turn
        ld (iy+17),3              ; shape 3 = native 96
        ld (iy+13),128
        ld (iy+12),4
        pop iy
VolcNextRock:
        ld hl,VolcRockLeft
        dec (hl)
        jr nz,VolcRockBirth
        ret
VolcVelocity:
        ld a,(Frames)
        ld c,a
        and 3
        jr nz,VolcPower
        ld a,c
        srl a
        add a,(iy+14)
        and 31
        ld b,a
        ld a,4
        jr VolcVector
VolcPower:
        ld b,(iy+14)
VolcVector:
        ld c,a                      ; vector multiplier 1..4
        ld a,b
        add a,a
        add a,a
        ld e,a
        ld d,0
        ld hl,VolcVectors
        add hl,de
        ld e,(hl)
        inc hl
        ld d,(hl)
        inc hl
        push hl
        call VolcMul
        ld (iy+7),l
        ld (iy+8),h
        pop hl
        ld e,(hl)
        inc hl
        ld d,(hl)
        call VolcMul
        ld (iy+9),l
        ld (iy+10),h
        ret
VolcMul:
        ld hl,0
        ld b,c
VolcMulAdd:
        add hl,de
        djnz VolcMulAdd
        ret

VolcProjectile:
        cp 9
        jr nz,VolcInFlight
        ld (iy+0),4
        jp VolcVelocity
VolcInFlight:
        cp 6
        jr nc,VolcLanded
        push af
        call VolcMove
        pop af
        ld l,(iy+11)
        ld h,(iy+12)
        ld b,h
        cp 5
        jr z,VolcFall
        ld de,-8
        add hl,de
        ld (iy+11),l
        ld (iy+12),h
        ld a,(iy+13)
        sub b
        ld (iy+13),a
        cp 72
        ret nc
        inc (iy+0)
        jr VolcZeroVertical
VolcFall:
        ld de,16
        add hl,de
        ld (iy+11),l
        ld (iy+12),h
        ld a,(iy+13)
        add a,b
        ld (iy+13),a
        cp 128
        ret c
        inc (iy+0)
VolcZeroVertical:
        xor a
        ld (iy+11),a
        ld (iy+12),a
        ret
VolcMove:
        ; Read both velocities sequentially. The two Q16.8 additions keep
        ; HL on the coordinates and use the velocity sign for byte three.
        push iy
        pop hl
        ld de,7
        add hl,de
        ld c,(hl)
        inc hl
        ld b,(hl)
        inc hl
        ld e,(hl)
        inc hl
        ld d,(hl)
        push iy
        pop hl
        inc hl
        macro VolcAddAxis low, high
        ld a,(hl)
        add a,low
        ld (hl),a
        inc hl
        ld a,(hl)
        adc a,high
        ld (hl),a
        inc hl
        ld a,0
        bit 7,high
        jr z,.carry
        dec a
.carry:
        adc a,(hl)
        ld (hl),a
        endmacro
        VolcAddAxis c,b
        inc hl
        VolcAddAxis e,d
        ret
VolcLanded:
        cp 8
        jp z,VolcRest
        cp 7
        jr z,VolcRolling
        ld a,(iy+14)
        srl a
        ld e,a
        ld d,0
        ld hl,VolcLanding
        add hl,de
        ld a,(hl)
        inc a
        jr z,VolcSettle
        dec a
        ld (iy+18),a
        inc (iy+0)
        ret
VolcSettle:
        ld a,(iy+15)
        or a
        jr z,VolcLandingFrame
        dec (iy+15)
        ret
VolcLandingFrame:
        ld (iy+15),16
        ld a,(iy+16)
        add a,4                     ; native 97, 98, 99 at 17-tick intervals
        ld (iy+17),a
        inc (iy+16)
        ld a,(iy+16)
        cp 3
        ret c
        call VolcMaterial
        cp 5
        jp nc,VolcRetire
        ld (iy+0),8
        ret
VolcRolling:
        call VolcMaterial
        cp 5
        jp nc,VolcRetire
        ld a,(iy+15)
        or a
        jr z,VolcRollingPose
        dec (iy+15)
        jp VolcMove
VolcRollingPose:
        ld (iy+15),8
        ld a,(iy+18)
        cp 1
        ld a,10                    ; left/right families $DE98
        jr c,VolcRollingIndex
        ld a,(iy+18)
        cp 3
        ld a,10
        jr z,VolcRollingIndex
        ld a,7
VolcRollingIndex:
        add a,(iy+16)
        bit 1,(iy+18)                ; families 0/1 use the flipped SAT shape
        jr nz,VolcRollingTurn
        add a,6
VolcRollingTurn:
        ld (iy+17),a
        inc (iy+16)
        ld a,(iy+16)
        cp 3
        jp c,VolcMove
        ld (iy+16),0
        jp VolcMove
VolcRest:
        inc (iy+15)
        ret nz
        inc (iy+19)
        bit 1,(iy+19)
        jp nz,VolcRetire
        ret
VolcMaterial:
        ld l,(iy+2)
        ld h,(iy+3)
        ld e,(iy+5)
        ld d,(iy+6)
        jp VolcGround

VolcDraw:
        ; Carry projected centres in BC (Y) and HL (X). An airborne
        ; rock inside the field needs neither contact probes nor clipping.
        ld hl,(VolcOrigin)
        ld e,(iy+2)
        ld d,(iy+3)
        or a
        sbc hl,de
        ld b,h
        ld c,l
        ld de,24
        add hl,de
        ld a,h
        or a
        ret nz
        ld a,l
        cp 252
        ret nc
        ld l,(iy+5)
        ld h,(iy+6)
        ld de,(CameraWorld)
        or a
        sbc hl,de
        ld a,h
        or b
        jr nz,VolcSlowDraw
        ld a,l
        sub 16
        jr c,VolcSlowDraw
        ld e,a
        ld a,c
        dec a
        cp 187
        jr nc,VolcSlowDraw
        sub 16
        ld d,a
        ld a,(iy+0)
        cp 4
        jr c,VolcInsideVent
        cp 6
        jr c,VolcInsideAir
        cp 9
        jr nc,VolcInsideRock
        ; Protected or airborne players cannot touch a resting rock.
        ; Keep the already projected top-left when no contact is possible.
        ld a,(Cooldown)
        or a
        jr nz,VolcInsideRock
        ld a,(DriveAirborne)
        or a
        jr z,VolcSlowDraw
VolcInsideRock:
        ld b,VolcRockAttr
        jr VolcInsidePattern
VolcInsideVent:
        cp 3
        jr c,VolcInsideVentBit
        ld a,2
VolcInsideVentBit:
        ld hl,VolcVentBits
        or (hl)
        ld (hl),a
        ld b,VolcVentAttr
VolcInsidePattern:
        ld l,(iy+17)
        ld h,0
        ld a,(VolcPatternBase)
        add a,l
        ld l,a
        ld a,(VolcPatternBase+1)
        adc a,h
        ld h,a
        ld c,(hl)
        jr VolcInside
VolcInsideAir:
        ld a,(VolcAirPattern)
        ld c,a
        ld b,VolcRockAttr
VolcInside:
        ; Check capacity without losing the cached position or pattern.
        exx
        push ix
        pop hl
        ld de,SatBuffer+(125-4)*4+1
        or a
        sbc hl,de
        exx
        ret nc
        jp VolcQuadInterior
VolcSlowDraw:
        ld (VolcY),bc
        ld (VolcX),hl
        ld de,24
        add hl,de
        ld de,304
        or a
        sbc hl,de
        ret nc
        ld a,(iy+0)
        cp 4
        jr nc,VolcRockDraw
        cp 3
        jr c,VolcVentDraw
        ld a,2
VolcVentDraw:
        ld hl,VolcVentBits
        or (hl)
        ld (hl),a
        jr VolcSprite
VolcRockDraw:
        cp 6
        jr c,VolcSprite
        cp 9
        call c,VolcContact
VolcSprite:
        push ix
        pop hl
        ld de,SatBuffer+(125-4)*4+1
        or a
        sbc hl,de
        ret nc
        ld e,(iy+17)
        ld d,0
        ld hl,(VolcPatternBase)
        add hl,de
        ld c,(hl)
        ld a,(iy+0)
        cp 4
        ld b,VolcVentAttr
        jr c,EmitResidentQuad
        ld b,VolcRockAttr
; VolcX/Y = centre, B = attributes, C = first pattern. Caller reserves
; four SAT entries. Shared by resident 32x32 props.
EmitResidentQuad:
        ld hl,(VolcX)
        ld a,h
        or a
        jp nz,VolcClipQuad
        ld a,l
        sub 16
        jp c,VolcClipQuad
        ld e,a
        ld hl,(VolcY)
        ld a,h
        or a
        jr nz,VolcClipRows
        ld a,l
        dec a
        cp 187
        jr nc,VolcClipRows
        sub 16
        ld d,a
VolcQuadInterior:
        ; The simulation owns interrupts. Eight PUSHes write the ordinary
        ; quad back to front without indexing sixteen individual SAT bytes.
        ld h,b
        ld l,e                       ; HL = left X and attributes
        ld a,c
        add a,3
        ld e,d
        ld d,a
        ld bc,16
        add ix,bc
        ld a,e
        add a,16
        ld e,a                       ; DE = bottom right pattern and Y
        ld b,h
        ld a,l
        add a,16
        ld c,a                       ; BC = right X and attributes
        ld (VolcSatStack),sp
        ld sp,ix
        push bc
        push de
        dec d
        push hl
        push de
        ld a,e
        sub 16
        ld e,a
        dec d
        push bc
        push de
        dec d
        push hl
        push de
        ld sp,(VolcSatStack)
        ret
VolcClipRows:
        ; Both X positions are on screen. Check the signed Y once per pair
        ; of adjacent cells instead of repeating clipping and SAT capacity
        ; checks four times. VolcSprite already reserved the whole quad.
        push bc
        ld hl,(VolcY)
        ld a,l
        sub 17
        ld d,a
        ld a,h
        sbc a,0
        call VolcRow
        pop bc
        inc c
        inc c
        ld hl,(VolcY)
        ld a,l
        sub 1
        ld d,a
        ld a,h
        sbc a,0
VolcRow:
        or a
        jr z,VolcRowBelowTop
        inc a
        ret nz
        ld a,d
        cp 240
        ret c                   ; a negative row is visible from Y=-16
        jr VolcRowVisible
VolcRowBelowTop:
        ld a,d
        cp 204
        ret nc
        cp 187
        jr c,VolcRowVisible
        set 5,b
VolcRowVisible:
        ld (ix+0),d
        ld (ix+1),c
        ld (ix+2),e
        ld (ix+3),b
        inc c
        ld (ix+4),d
        ld (ix+5),c
        ld a,e
        add a,16
        ld (ix+6),a
        ld (ix+7),b
        ld bc,8
        add ix,bc
        ret
VolcClipQuad:
        ; The caller has already reserved four SAT entries. Clip each
        ; horizontal pair once in Y, then encode its visible columns.
        push bc
        ld hl,(VolcY)
        ld de,-17
        add hl,de
        call VolcEdgeRow
        pop bc
        inc c
        inc c
        ld hl,(VolcY)
        dec hl
VolcEdgeRow:
        ld a,h
        or a
        jr nz,VolcEdgeAbove
        ld a,l
        cp 204
        ret nc
        cp 187
        jr c,VolcEdgeColumns
        set 5,b
        jr VolcEdgeColumns
VolcEdgeAbove:
        inc a
        ret nz
        ld a,l
        cp 240
        ret c
VolcEdgeColumns:
        ld d,l
        ld hl,(VolcX)
        ld a,h
        or a
        jr z,VolcEdgeLeft
        dec a
        jr nz,VolcEdgeNegative
        ; Centre is on or beyond the right edge. Its left sprite
        ; still fits when the centre is in 256..271.
        ld a,l
        cp 16
        ret nc
        add a,240
        jr VolcEdgeWrite
VolcEdgeNegative:
        inc h
        ret nz
        ld a,l
        cp 241
        ret c
        set 0,b
        set 1,b
        inc c
        jr VolcEdgeWrite
VolcEdgeLeft:
        ld a,l
        or a
        jr z,VolcEdgeRight
        sub 16
        push bc
        set 0,b
        set 1,b
        call VolcEdgeWrite
        pop bc
VolcEdgeRight:
        inc c
        ld a,l
VolcEdgeWrite:
        ld (ix+0),d
        ld (ix+1),c
        ld (ix+2),a
        ld (ix+3),b
        inc ix
        inc ix
        inc ix
        inc ix
        ret

; $3BD0 only tests a stone once it sets its ground flag. Four points of
; the straight chassis from $99F2 each test an occupied pixel in its pattern.
VolcContact:
        ld a,(DriveAirborne)
        ld b,a
        ld a,(PlayerBlast)
        or b
        ld b,a
        ld a,(Cooldown)
        or b
        ld b,a
        ld a,(TouchDelay)
        or b
        ret nz
        ld a,(PlayerX)
        add a,8
        ld l,a
        ld h,0
        ld de,(VolcX)
        or a
        sbc hl,de
        ld de,22
        add hl,de
        ld a,h
        or a
        ret nz
        ld a,l
        cp 44
        ret nc
        sub 6                     ; signed centre difference +16
        ld (VolcProbeX),a
        ld hl,PlayerY+27
        ld de,(VolcY)
        or a
        sbc hl,de
        ld a,h
        or a
        ret nz
        ld a,l
        cp 54
        ret nc
        sub 11
        ld (VolcProbeY),a
        ld bc,VolcProbes
        ld a,(iy+17)
        cp 13
        jr c,VolcContactShape
        ; Rolling poses 13..18 mirror 7..12. Reverse the probe X around
        ; pixel 15.5 and use the original mask with negated X offsets.
        ld bc,VolcMirroredProbes
        ld a,31
        ld hl,VolcProbeX
        sub (hl)
        ld (hl),a
        ld a,(iy+17)
        sub 6
VolcContactShape:
        sub 3
        rrca
        ld h,a
        and 080h
        ld l,a
        ld a,h
        and 7
        ld h,a                       ; shape * 128
        ld de,VolcMasks
        add hl,de
        ld (VolcMaskPtr),hl
        xor a
        ld (VolcFlags),a
        ld h,b
        ld l,c
        ld b,4
VolcProbe:
        ld a,(VolcFlags)
        rrca
        ld (VolcFlags),a
        ld a,(VolcProbeX)
        add a,(hl)
        inc hl
        ld e,a
        ld a,(VolcProbeY)
        add a,(hl)
        inc hl
        push hl
        cp 32
        jr nc,VolcNextProbe
        add a,a
        add a,a
        ld c,a
        ld a,e
        cp 32
        jr nc,VolcNextProbe
        srl a
        srl a
        srl a
        add a,c
        ld l,a
        ld h,0
        ld a,e
        and 7
        ld de,(VolcMaskPtr)
        add hl,de
        ld c,(hl)
        ld e,a
        ld d,0
        ld hl,VolcBit
        add hl,de
        ld a,(hl)
        and c
        jr z,VolcNextProbe
        ld hl,VolcFlags
        set 3,(hl)                  ; after four scans bit 0 is the first corner
VolcNextProbe:
        pop hl
        djnz VolcProbe
        ld a,(VolcFlags)
        or a
        ret z
        call AudioTouch
        ld a,(iy+0)
        cp 8
        jr nz,VolcPush
        ld a,(PickGear)
        bit 2,a
        jr nz,VolcPush
VolcDamage:
        push ix
        push iy
        call VolcanWreck            ; sticky stone's +$1F bit0 marks player lethal
        pop iy
        pop ix
        ret
VolcPush:
        ld a,(DriveSpin)
        or a
        ret nz                      ; $8736 suppresses corner forces during spin
        ld a,(VolcFlags)
        cp 15
        jr z,VolcDamage
        add a,a
        ld e,a
        ld d,0
        ld hl,VolcContactForce
        add hl,de
        ld a,(hl)
        cp 127
        jp z,HeliDamage             ; $886C uses the same player state 5
        ld (PlayerImpulse),a
        inc hl
        ld a,(hl)
        ld (DriveImpulseY),a
        ret
; $875A cases 0..15. X uses Q4.4, Y keeps Q8.8 ($0020). 127 = spin.
VolcContactForce:
        db 0,0, 32,-32, -32,-32, 0,-32, 32,32, 32,0, 127,0, 127,0
        db -32,32, 127,0, -32,0, 127,0, 0,32, 127,0, 127,0, 0,0
VolcProbeX equ VolcEnd
VolcProbeY equ VolcEnd+1
VolcMaskPtr equ VolcEnd+2
VolcOrigin equ VolcEnd+4
VolcSatStack equ VolcEnd+6
VolcPatternBase equ VolcEnd+8
VolcProbes:
        db -6,-8, 5,-8, -5,11, 4,11
VolcMirroredProbes:
        db 6,-8, -5,-8, 5,11, -4,11
VolcBit:
        db 1,2,4,8,16,32,64,128
        include "volcan_tables.inc"
