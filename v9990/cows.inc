; Fifth course cattle. $1BD7A scans the 357 entries at $1C0B0, beginning
; 288 pixels ahead. Each occupied native slot has its own heading and velocity.
CowSlots        equ 0ce00h         ; 20 slots, 10 bytes each
CowStride       equ 10            ; state, Y16, X16, heading, timer, tile, moo owner, hit
CowNext         equ 0cec8h
CowMoo          equ 0cecah
CowAhead        equ 0cecbh
CowScreenOrigin equ 0cecdh
CowSpriteX      equ 0ced1h

CowsLoad:
        ld a,(Stage)
        cp 1
        ld hl,GrassCharsChunks
        jr z,CowUpload
        cp 4
        ret nz
        ld hl,CowSlots
        ld de,CowSlots+1
        ld bc,20*CowStride-1
        ld (hl),0
        ldir
        xor a
        ld (CowMoo),a
        ld hl,HerdPtr
        ld (CowNext),hl
        ld hl,CowCharsChunks
CowUpload:
        push hl
        ld hl,07800h
        ld a,3
        call SetAddress
        pop hl
        jp UploadChunks

CowsDraw:
        ld a,(Stage)
        cp 4
        ret nz
        ld a,(Distance+1)
        cp 43                   ; first herd at 2CE0h minus 288
        ret c
        cp 95                   ; final herd at 5DA0h
        ret nc
        push iy
        ld a,HerdBank
        ld (BankReg),a
        ; All births this tick precede movement. Once a slot has been
        ; passed it cannot become free until the next scan.
        ld c,0
CowSpawn:
        ld hl,(CowNext)
        ld e,(hl)
        inc hl
        ld d,(hl)
        ld hl,(Distance)
        push bc
        ld bc,288
        add hl,bc
        pop bc
        or a
        sbc hl,de
        jr c,CowUpdate
        ld h,CowSlots/256
        ld l,c
CowFindFree:
        ld a,l
        cp 20*CowStride
        jr nc,CowHerdFull
        ld a,(hl)
        or a
        jr z,CowBirth
        ld a,l
        add a,CowStride
        ld l,a
        jr CowFindFree
CowHerdFull:
        ld c,l                    ; drop further entries until the next tick
        ld hl,(CowNext)
        ld de,6
        add hl,de
        jr CowNextSpawn
CowBirth:
        ld (hl),1
        inc l
        ex de,hl
        ld hl,(CowNext)
        ; Copy Y, X and heading, then insert the animation counter.
        repeat 5
        ldi
        endrepeat
        xor a
        ld (de),a
        inc e
        ldi
        ld (de),a
        inc e
        ld (de),a
        inc e
        ld c,e
CowNextSpawn:
        ld (CowNext),hl
        jr CowSpawn

CowUpdate:
        ld hl,(CameraWorld)
        ld de,8
        add hl,de
        ld (CowScreenOrigin),hl
        jp CowScan

CowPosition:
        ld (CowSpriteX),hl
        ld a,(iy+0)
        cp 1
        jr nz,CowMoving
        ; $1BE2A opens a wider cone as the driver closes to 112,80,48 pixels.
        ld hl,(CowAhead)
        ld de,207+GameShift-PlayerY
        or a
        sbc hl,de
        ld a,h
        or a
        jp nz,CowDrawSprite
        ld a,l
        cp 112
        jp nc,CowDrawSprite
        cp 48
        jr c,CowFlee
        cp 80
        ld c,96
        jr c,CowNear
        ld c,48
CowNear:
        call CowAbsX
        cp c
        jp nc,CowDrawSprite
CowFlee:
        call CowPlayerOffset
        bit 7,h
        ld a,3
        jr nz,CowFleeSet
        ld a,5
CowFleeSet:
        ld (iy+0),a
        ld a,(CowMoo)
        or a
        jp nz,CowDrawSprite
        ld hl,(CowSpriteX)
        ld a,h
        or a
        jp nz,CowDrawSprite
        inc a
        ld (iy+8),a
        ld (CowMoo),a
        call AudioCowFlee
        jp CowDrawSprite
CowRetire:
        xor a
        ld (iy+0),a
        or (iy+8)
        ret z
        xor a
        ld (CowMoo),a
        ret

CowMoving:
        ld l,(iy+3)
        ld h,(iy+4)
        bit 1,(iy+0)
        jr z,CowRight
        dec hl
        jr CowMoved
CowRight:
        inc hl
CowMoved:
        ld (iy+3),l
        ld (iy+4),h
        ld a,h
        cp 3
        jr nc,CowRetire
        inc (iy+6)
        ld a,(iy+6)
        and 15
        jr nz,CowAnim
        ld a,(iy+5)
        bit 1,(iy+0)
        jr z,CowTurnRight
        cp 6
        jr z,CowAnim
        jr CowTurnMinus
CowTurnRight:
        cp 2
        jr z,CowAnim
        jr c,CowTurnPlus
        cp 6
        jr nc,CowTurnPlus
CowTurnMinus:
        dec a
        jr CowNewAngle
CowTurnPlus:
        inc a
CowNewAngle:
        and 7
        ld (iy+5),a
CowAnim:
        ld a,(Frames)
        and 12
        add a,a
        add a,(iy+5)
        ld l,a
        ld h,0
        ld de,CowSteps
        add hl,de
        ld a,(hl)
        ld (iy+7),a
        ; The native actor plays $2B on its contact bit. Test the two chassis
        ; at ground level and rearm the edge once they separate.
        ld a,(DriveAirborne)
        or a
        jr nz,CowNoHit
        ld hl,(CowAhead)
        ld de,207+GameShift-PlayerY-12
        or a
        sbc hl,de
        ld a,h
        or a
        jr nz,CowNoHit
        ld a,l
        cp 25
        jr nc,CowNoHit
        call CowAbsX
        cp 12
        jr nc,CowNoHit
        bit 0,(iy+9)
        jr nz,CowDrawSprite
        inc (iy+9)
        call AudioCowHit
        jr CowDrawSprite
CowNoHit:
        ld (iy+9),0
CowDrawSprite:
        ld hl,(CowSpriteX)
        ld a,h
        or a
        ld b,0                  ; use the fifth-course background palette
        jr z,CowOnX
        inc a
        ret nz
        ld a,l
        cp 241
        ret c
        ld b,3                  ; sign-extend X bits 9..8 for -15..-1
CowOnX:
        ld c,l
        ld hl,(CowAhead)
        ld a,h
        or a
        ret nz
        ld a,207+GameShift-9   ; sprite Y register is top minus one
        sub l
        cp 204
        jr c,CowOnY
        cp 241
        ret c
CowOnY:
        ld d,a
        ; The cursor is four-byte aligned. Check capacity only when the
        ; sprite survived both clipping axes.
        ld a,ixh
        cp (SatBuffer+125*4)/256
        jr c,CowWriteSprite
        ret nz
        ld a,ixl
        cp (SatBuffer+125*4)&255
        ret nc
CowWriteSprite:
        ld (ix+0),d
        ld (ix+2),c
        ld a,(iy+7)
        ld (ix+1),a
        ld a,d
        sub 187
        cp 17
        jr nc,CowPriority
        set 5,b
CowPriority:
        ld (ix+3),b
        ld de,4
        add ix,de
        ret
CowAbsX:
        call CowPlayerOffset
        bit 7,h
        jr z,CowAbsPos
        xor a
        sub l
        ld l,a
        sbc a,a
        sub h
        ld h,a
CowAbsPos:
        ld a,h
        or a
        ld a,255
        ret nz
        ld a,l
        ret
CowPlayerOffset:
        ld hl,(CowSpriteX)
        ld a,(PlayerX)
        ld e,a
        ld d,0
        or a
        sbc hl,de
        ret
CowSteps: incbin "cow_steps.bin"
