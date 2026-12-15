; Stage 4. $18000..$2ffff and $37800..$37fff are free for its special sprites.
VolcanLoad:
        ld a,(Stage)
        cp 3
        ret nz
        ld hl,VolcSlots
        ld de,VolcSlots+1
        ld bc,VolcEnd-VolcSlots-1
        ld (hl),0
        ldir
        ld hl,VolcEvents
        ld (VolcNext),hl
        ld a,12
        ld (VolcSheet),a
        ld a,1
        ld hl,08000h
        call SetAddress
        ld hl,VolcSheetsChunks
        call UploadChunks
        ld a,3
        ld hl,07800h
        call SetAddress
        ld hl,VolcLastChunks
        jp UploadChunks
VolcanPresent:
        ld a,(Stage)
        cp 3
        ret nz
        ld a,(Distance+1)
        cp 061h
        ret c
        ld a,(Phase)
        dec a
        jr nz,VolcanSelectSheet
        ld hl,VolcLavaTicks
        ld a,(hl)
        inc (hl)
        and 3
        jr nz,VolcanSelectSheet
        ld a,ActorLogicBank
        ld (BankReg),a
        ld a,(hl)
        call VolcPalette
VolcanSelectSheet:
        ld a,(Distance+1)
        cp 102
        ret c
        ld a,25
        out (RegSelect),a
        ld a,(VolcSheet)
        out (RegData),a
        ret
VolcanStep:
        ld a,(Stage)
        cp 3
        ret nz
        ld a,(Distance+1)
        cp 102                  ; first native emitter at $6860, 336 px ahead
        ret c
        ld a,ActorLogicBank
        ld (BankReg),a
        jp VolcTick

VolcanWreck:
        call ImpactCrashPlayer
        jp HeliRestoreBank

; HL=world Y, DE=world X. The 55 emitters use a small subset of the
; course. A predecoded row contains the exact material of every uniform
; cell. The mixed cells use the common per-pixel routine.
VolcGround:
        ld a,h
        sub 060h
        cp 038h
        jr nc,VolcGroundPixel
        ld b,h
        ld c,l
        ld h,a
        ld a,d
        cp 3
        jr nc,VolcGroundRestoreY
        srl h
        rr l
        srl h
        rr l
        res 0,l                 ; 2*((Y-$6000)/8)
        rlca
        rlca
        rlca
        rlca
        or h
        or 080h                 ; page X=0, 256, 512 starts at $8000, $9000, $A000
        ld h,a
        ld a,VolcSurfaceBank
        ld (BankReg),a
        ld a,(hl)
        inc hl
        ld h,(hl)
        ld l,a                  ; 16-byte aligned row
        ld a,e
        rrca
        rrca
        rrca
        rrca
        and 15
        or l
        ld l,a
        ld a,(hl)
        bit 3,e
        jr z,VolcGroundNibble
        rrca
        rrca
        rrca
        rrca
VolcGroundNibble:
        and 15
        cp 15
        jp nz,PursuitRestoreValue
VolcGroundRestoreY:
        ld h,b
        ld l,c
VolcGroundPixel:
        ld b,d
        ld c,e
        jp ActorMaterial
