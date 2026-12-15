; Native actor 04. $E77A chooses the stage event list. $E7C2 dispatches
; one descriptor per tick as soon as its Y is at most 336px ahead.
; Twenty slots: state, Y16, X16, X fraction, signed half-pixel speed, age, unused[2].
TreeTick:
        ld hl,(TreeNext)
        ld e,(hl)
        inc hl
        ld d,(hl)
        ld hl,(Distance)
        ld bc,336
        add hl,bc
        or a
        sbc hl,de
        jr c,TreeUpdate
        ld iy,TreeSlots
        ld bc,10
        ld a,20
TreeFree:
        bit 0,(iy+0)
        jr z,TreeSpawn
        add iy,bc
        dec a
        jr nz,TreeFree
        ld hl,(TreeNext)
        ld de,4
        add hl,de
        jr TreeConsumed
TreeSpawn:
        ld hl,TreeCount
        inc (hl)
        ld (iy+0),1
        ld (iy+1),e
        ld (iy+2),d
        ld hl,(TreeNext)
        inc hl
        inc hl
        ld a,(hl)
        ld (iy+3),a
        inc hl
        ld a,(hl)
        ld (iy+4),a
        inc hl
        ld (iy+5),0
        ld (iy+7),0
TreeConsumed:
        ld (TreeNext),hl
TreeUpdate:
        call TreeSelectPalette
        ; Projectiles and equipment can be consumed here, but they can
        ; only become active earlier in the frame.
        ld a,(BazState)
        cp 4
        sbc a,a
        cpl
        ld b,a
        ld a,(PickGear)
        and 4
        or b
        ld hl,ShotTTL
        or (hl)
        ld (TreeShotActive),a
        ; Build the candidates once for all trees. Tree impacts can mark
        ; an actor dead, so the exact test still checks its live state.
        ld hl,TreeCandidates
        ld (hl),0
        ld de,(EnemyPrevious)
        ld a,(de)
        or a
        call nz,TreeCollectTraffic
        ld a,(TreeCount)
        or a
        if RanchDecorCount
        jp z,RanchMaybeDecor
        else
        ret z
        endif
        ld iy,TreeSlots
        ld b,20
TreeLoop:
        push bc
        bit 0,(iy+0)
        call nz,TreeOne
        ld de,10
        add iy,de
        pop bc
        djnz TreeLoop
        if RanchDecorCount
        jp RanchMaybeDecor
        endif
        ret
TreeSelectPalette:
        ld a,(Stage)
        cp 1
        ld a,(TreeColor2)
        jr z,TreePalette
        ld a,(TreeColor5)
TreePalette:
        ld (TreeAttr),a
        ret
TreeCollectTraffic:
        ex de,hl
        ld hl,EnemyActors+18
        ld bc,10*256+EnemySize
TreeCollectSlot:
        ld a,(hl)
        or a
        jr z,TreeCollectNext
        ld a,l
        sub 13                  ; offset of the slot's low world Y byte
        ld (de),a
        inc de
TreeCollectNext:
        ld a,l
        add a,c
        ld l,a
        djnz TreeCollectSlot
        xor a
        ld (de),a
        ret
TreeOne:
        ld l,(iy+1)
        ld h,(iy+2)
        ld de,(Distance)
        or a
        sbc hl,de
        bit 7,h
        jr z,TreeWorld
        ld (iy+0),0
        ld hl,TreeCount
        dec (hl)
        ret
TreeWorld:
        ld de,207+GameShift
        ex de,hl
        or a
        sbc hl,de
        ld (TreeY),hl
        ld a,(iy+0)
        cp 1
        jr z,TreePosition
        ; $F3E8 uses +/- $80, $100, $180 and $200 in Q8.
        ld a,(iy+6)
        sra a
        ld b,a
        ld a,(iy+5)
        jr nc,TreeAddFraction
        add a,128
TreeAddFraction:
        ld (iy+5),a
        ld a,(iy+3)
        adc a,b
        ld (iy+3),a
        ld a,0
        bit 7,b
        jr z,TreeMoveX
        dec a
TreeMoveX:
        adc a,(iy+4)
        ld (iy+4),a
        inc (iy+7)
        ld a,(iy+7)
        cp 47                   ; $F3E2..F42A returns to zoom $80 on tick 47
        jr c,TreePosition
        ld (iy+0),1
        ld (iy+7),0
TreePosition:
        ; Movement has already updated the slot. Reject rows outside the
        ; screen before projecting the tree's horizontal position.
        ld hl,(TreeY)
        ld de,16
        add hl,de
        ld a,h
        or a
        ret nz
        ld a,l
        cp 236
        ret nc
        ld l,(iy+3)
        ld h,(iy+4)
        ld de,(CameraWorld)
        or a
        sbc hl,de
        ld (TreeX),hl
        ; Test a signed 32-pixel box against the visible playfield.
        ld de,16
        add hl,de
        ld de,288
        or a
        sbc hl,de
        ret nc
        ld a,(iy+0)
        cp 1
        jp nz,TreeDraw
        ld hl,(TreeX)
        ld a,h
        or a
        jp nz,TreeDraw
        ld a,(TreeShotActive)
        or a
        jr z,TreeCheckPlayer
        ld a,l
        sub 8
        ld e,a
        ld hl,(TreeY)
        ld a,l
        sub 16
        ld d,a
        ; The basic shot, fragments and shield emitters carry bit 6 to the
        ; target via $93DA. Reuse their four-point collision test.
        call ShotHitCar
        jr c,TreeLaunch
TreeCheckPlayer:
        ld a,(PlayerBlast)
        or a
        jp nz,TreeCheckTraffic
        ld a,(Cooldown)
        or a
        jp nz,TreeCheckTraffic
        ld a,(DriveJumpPhase)
        or a
        jp nz,TreeCheckTraffic
        ; The visibility test limited Y to -16..219. No negative
        ; coordinate can match the player's 148..176 band modulo 256.
        ld a,(TreeY)
        sub PlayerY-14
        cp 29
        jp nc,TreeCheckTraffic
        ld a,(PlayerX)
        add a,21
        ld hl,TreeX
        sub (hl)
        cp 27
        jp nc,TreeCheckTraffic
        ld a,(PickGear)
        bit 2,a
        jr nz,TreeLaunch
        push ix
        push iy
        call TreeCrash           ; $86A8 sets the player's wreck bit on contact
        pop iy
        pop ix
TreeLaunch:
        call TreeAward
        ld a,(PlayerX)
        add a,8
TreeLaunchFromX:
        ld hl,TreeX
        sub (hl)
        ld c,0
        jr nc,TreeLaunchStep
        neg
        inc c
TreeLaunchStep:
        cp 32
        jr c,TreeLaunchBucket
        ld a,31
TreeLaunchBucket:
        rrca
        rrca
        rrca
        and 3
        inc a
        dec c
        jr z,TreeLaunchX
        neg
TreeLaunchX:
        ld (iy+6),a
        ld (iy+0),3
        ld (iy+7),0
TreeDraw:
        push ix
        pop hl
        ld de,SatBuffer+4*122
        or a
        sbc hl,de
        ret nc                  ; reserve enough of the 125 SAT slots for all four tiles
        ld a,(iy+0)
        cp 1
        ld c,48
        jr z,TreePattern
        ld a,(iy+7)
        and 12                  ; four ticks per native sprite at $F478
        add a,52
        ld c,a
        cp 64
        jr nz,TreePattern
        ld a,(Stage)
        cp 4
        jr nz,TreePattern
        ld c,80                 ; the ranch keeps its last tree pose beyond the rotor row
TreePattern:
        ; Share the four-cell SAT writer with volcanic props. Trees and
        ; volcanic actors run on different courses.
        ld hl,(TreeX)
        ld (VolcX),hl
        ld hl,(TreeY)
        ld (VolcY),hl
        ld a,(TreeAttr)
        ld b,a
        jp EmitResidentQuad
; $F31A calls the native mask probe at the tree centre. Only a live rival can
; receive bit 7. The tree rebounds, but its own bit 6 stays clear ($F3C2).
TreeCheckTraffic:
        ld de,TreeCandidates
        ld a,(de)
        or a
        jp z,TreeDraw
        push ix
        ; Reject distant rivals using the low Y byte first. Wraparound can
        ; admit extra candidates, so retain the full signed test below.
        ld a,(iy+1)
        add a,16
        ld c,a
        ld h,EnemyActors/256
TreeCheckSlot:
        ld a,(de)
        inc de
        or a
        jr z,TreeNoTraffic
        ld l,a
        ld a,c
        sub (hl)
        cp 32
        jr nc,TreeCheckSlot
        jr TreeCheckNear
TreeNoTraffic:
        pop ix
        jp TreeDraw
TreeCheckNear:
        push bc
        push de
        ld de,-5
        add hl,de
        push hl
        pop ix
        ld a,(ix+18)            ; projected X is zero for a hidden/free record
        or a
        jp z,TreeNextSlot
        ld a,(ix+0)
        or a
        jp z,TreeNextSlot
        ld l,a
        ld h,ImpactDx/256
        ; The same low-byte rejection works in X, including a rival's
        ; side-impact offset. Only candidates near both axes need masks.
        ld a,(iy+3)
        add a,16
        sub (ix+2)
        sub (hl)
        cp 32
        jp nc,TreeNextSlot
        ld h,ImpactDead/256
        bit 0,(hl)
        jp nz,TreeNextSlot
        ld l,(iy+1)
        ld h,(iy+2)
        ld e,(ix+5)
        ld d,(ix+6)
        or a
        sbc hl,de
        ld de,16
        add hl,de
        ld a,h
        or a
        jr nz,TreeNextSlot
        ld a,l
        cp 32
        jr nc,TreeNextSlot
        ld c,l                  ; native signed Y + 16
        ld l,(ix+0)
        ld h,ImpactDx/256
        ld e,(hl)
        ld a,e
        add a,a
        sbc a,a
        ld d,a                  ; a side impact may have moved the rival's X
        ld l,(ix+2)
        ld h,(ix+3)
        add hl,de
        ex de,hl
        ld l,(iy+3)
        ld h,(iy+4)
        or a
        sbc hl,de
        ld de,16
        add hl,de
        ld a,h
        or a
        jr nz,TreeNextSlot
        ld a,l
        cp 32
        jr nc,TreeNextSlot
        ld d,a                  ; native signed X + 16
        rrca
        rrca
        rrca
        and 3
        ld e,a
        ld a,c
        add a,a
        add a,a
        or e
        ld e,a                  ; byte within this 128-byte silhouette
        ld a,(ix+17)
        and 7
        rrca
        ld h,a
        and 128
        or e
        ld l,a
        ld a,h
        and 3
        ld h,a
        ld a,d
        and 7
        ld de,TreeMasks
        add hl,de
        ld c,(hl)
        ld e,a
        ld d,0
        ld hl,TreeMaskBits
        add hl,de
        ld a,(hl)
        and c
        jr nz,TreeTrafficHit
TreeNextSlot:
        pop de
        pop bc
        ld h,EnemyActors/256
        jp TreeCheckSlot
TreeTrafficHit:
        pop de                   ; discard the scan position
        pop bc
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
        pop ix
        call TreeCrashTraffic
        ld a,(ImpactFinalX)
        add a,8
        jp TreeLaunchFromX
TreeMaskBits: db 1,2,4,8,16,32,64,128
TreeCandidates equ TreeCount+1    ; ten offsets into EnemyActors, plus zero
TreeShotActive equ TreeCandidates+11
TreeMasks: incbin "tree-hitmask.bin"
TreeColor2: incbin "tree2color.bin"
TreeColor5: incbin "tree5color.bin"
TreeList2: incbin "tree2.bin"
TreeList5: incbin "tree5.bin"
