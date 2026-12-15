; City Bomber uses one independent 32x32 sprite at the centre of each car
; in long grass. Player $8516/$8DE4 and rivals $160D8/$16306 select the
; same native patterns 94..97. Sixteen resident P1 patterns cover them.
        include "grass_bounds.inc"

GrassState      equ 0cf50h       ; 33 sprite-state bytes plus coverage, separate from BCD score
GrassSlotSize   equ 3            ; stable rival ID, ticks left, P1 pattern
GrassPlayerSlot equ GrassState + 10*GrassSlotSize
GrassCoverage   equ GrassPlayerSlot + GrassSlotSize

GrassReset:
        xor a
        ld hl,GrassState
        ld (hl),a
        ld de,GrassState+1
        ld bc,11*GrassSlotSize-1
        ldir
        ret

; Once per traffic tick. Every centre lookup is 0..255 pixels ahead
; of Distance. Whole pages of solid grass share one answer for all actors.
GrassPrepare:
        ld a,(Stage)
        dec a
        jr nz,GrassNoCover
        ld a,(Distance+1)
        cp GrassFirstPage
        jr c,GrassNoCover
        cp GrassPastPage
        jr nc,GrassNoCover
        cp GrassFullFirstPage
        jr c,GrassMixedCover
        cp GrassFullPastPage-1
        jr nc,GrassMixedCover
        ld hl,(CameraWorld)
        ld a,h
        or l
        jr nz,GrassMixedCover
        ld a,2
        jr GrassSetCoverage
GrassNoCover:
        xor a
        jr GrassSetCoverage
GrassMixedCover:
        ld a,1
GrassSetCoverage:
        ld (GrassCoverage),a
        ret

; Both callers check GrassCoverage before the call. Grass moves with the
; chassis, and disappears on takeoff, including the wind-up ($838C).
GrassPlayer:
        push bc
        push de
        push hl
        push iy
        ld iy,GrassPlayerSlot
        ld a,(DriveJumpPhase)
        or a
        jp nz,GrassClear
        ld a,(PlayerX)
        ld e,a
        ld d,PlayerY
        call GrassAtCentre
        jp nz,GrassClear
        ld d,PlayerY-16
        ld hl,(DriveSpeed)
        ld a,h
        or l
        jr z,GrassShow           ; retain the grass frame when stationary
        ld a,9                   ; $8E06 tests a signed countdown after subtracting
        sub h                    ; 9 - speedHi ticks per pose
        ld b,a
        ld c,240                 ; $8E1E reads the phase before incrementing
        jr GrassTick

; B = remaining actor slots in NextCar, DE = top/left of inner chassis.
; BC, DE, HL, IY preserved. IX advances only when the effect draws.
GrassRival:
        push bc
        push de
        push hl
        push iy
        ld a,10
        sub b
        ld c,a
        ld b,0
        ld iy,GrassState
        add iy,bc
        add iy,bc
        add iy,bc
        ld a,d
        add a,16
        ld d,a
        push bc
        call GrassAtCentre
        pop bc
        jp nz,GrassClear
        ld a,d
        sub 16
        ld d,a
        ld a,(CarID)
        cp (iy+0)
        jr z,GrassRivalSpeed
        ld (iy+0),a
        ld (iy+1),0
        ld (iy+2),0
GrassRivalSpeed:
        ld a,(iy+1)
        or a
        jr nz,GrassKeepPose
        ; Each projected record retains its index in the original actor array.
        ld l,c
        ld h,b
        add hl,hl
        ld bc,GrassSpeedFields
        add hl,bc
        ld c,(hl)
        inc hl
        ld h,(hl)
        ld l,c
        ld a,11                 ; $16334: delay = 11 - speedHi
        sub (hl)
        ld b,a
        ld c,244                 ; $1631A increments the rival phase first
        jr GrassNextPose
GrassTick:
        ld a,(iy+1)
        or a
        jr z,GrassNextPose
GrassKeepPose:
        dec (iy+1)
        jr GrassShow
GrassNextPose:
        dec b
        ld (iy+1),b
        ld a,(iy+2)
        or a
        jr nz,GrassAdvancePose
        ld a,c
        jr GrassSetPose
GrassAdvancePose:
        add a,4
        and 12
        or 240
GrassSetPose:
        ld (iy+2),a
GrassShow:
        ld c,(iy+2)
        bit 7,c
        jr z,GrassReturn
        xor a                   ; rural road palette for the transparent tufts
        call EmitCarParts
        jr GrassReturn
GrassClear:
        xor a
        ld (iy+2),a
        ld (iy+1),a
GrassReturn:
        pop iy
        pop hl
        pop de
        pop bc
        ret

GrassAtCentre:
        ld a,(GrassCoverage)
        cp 2
        ret z
        call ImpactProbe
        ld a,(ImpactMaterial)
        cp 6
        ret

GrassSpeedFields:
        dw EnemyActors+EnemySize*0+8
        dw EnemyActors+EnemySize*1+8
        dw EnemyActors+EnemySize*2+8
        dw EnemyActors+EnemySize*3+8
        dw EnemyActors+EnemySize*4+8
        dw EnemyActors+EnemySize*5+8
        dw EnemyActors+EnemySize*6+8
        dw EnemyActors+EnemySize*7+8
        dw EnemyActors+EnemySize*8+8
        dw EnemyActors+EnemySize*9+8
