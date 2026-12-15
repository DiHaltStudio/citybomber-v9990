; The chassis window uses patterns 32..47 of the active sprite sheet.
; High jumps come from $50000 and steering / small jumps from $58000.
JumpWanted      equ 0cf42h
JumpPages       equ 0cf43h           ; cache tags for R25=6,8,10,12
TreeSlots       equ 0d400h           ; twenty actors, ten bytes each
TreeNext        equ 0d4c8h
TreeAttr        equ 0d4cah
TreeX           equ 0d4cbh
TreeY           equ 0d4cdh
TreeCount       equ 0d4cfh

RoadsideLoad:
        xor a
        ld (JumpWanted),a
        ld hl,JumpPages
        ld (hl),CruisingPage
        ld de,JumpPages+1
        ld bc,3
        ldir
        ld a,5
        ld hl,0
        call SetAddress
        ld hl,JumpCacheChunks
        call UploadChunks
        ld a,5
        ld hl,08000h
        call SetAddress
        ld hl,SteerCacheChunks
        call UploadChunks
        ld a,3
        ld hl,01000h
        call SetAddress
        ld hl,PlayerOriginalChunks
        call UploadChunks        ; restore the cruising row on the primary sheet
        ld a,(Stage)
        or a
        ret z
        cp 2
        ret z
        ld a,3
        ld hl,01800h
        call SetAddress
        ld a,(Stage)
        ld hl,RoadActors4Chunks
        cp 3
        jp z,UploadChunks
        ld hl,RoadActors2Chunks
        ld de,TreeList2
        cp 1
        jr z,TreeLoad
        ld hl,RoadActors5Chunks
        ld de,TreeList5
TreeLoad:
        ld (TreeNext),de
        call UploadChunks
        xor a
        ld (TreeCount),a
        ld hl,TreeSlots
        ld de,TreeSlots+1
        ld bc,200-1
        ld (hl),a
        ldir
        ret
JumpPresent:
        ld a,(JumpWanted)
        or a
        ret z
        ld c,a
        ld a,(Stage)
        and 0fdh                ; city and freeway select the next rotor sheet
        ld a,(HeliSheetNext)
        jr z,JumpSheet
        ld a,(Stage)
        cp 3
        ld a,12
        jr nz,JumpSheet
        ld a,(Distance+1)
        cp 102
        ld a,12
        jr c,JumpSheet
        ld a,(VolcSheet)
JumpSheet:
        rrca
        ld b,a                 ; DY high byte = R25/2 for 128 bytes per scanline
        sub 3
        ld e,a
        ld d,0
        ld hl,JumpPages
        add hl,de
        ld a,(hl)
        cp c
        ret z
        ld (hl),c
        ld a,c
        bit 7,a
        jp nz,FreewayPlayerPresent
        dec a
        rrca
        rrca
        rrca
        rrca
        ld d,a
        and 15
        add a,2                 ; interleaved source starts at physical $50000
        ld h,a
        ld a,d
        and 0f0h
        ld d,a
        ld e,020h              ; DY low byte: patterns 32..47, just before the trees
SpriteRowCopy:
        ld c,2                  ; SX bit 9 selects the upper P1 bank
        jr SpriteRowWait
SpriteRowCopyLow:
        ld c,0
SpriteRowWait:
        ; A high jump and a visible ranch rotor can request a row on the
        ; same VBlank. CE must clear before programming the next command.
        in a,(065h)
        rrca
        jr c,SpriteRowWait
        ld a,32
        out (RegSelect),a
        xor a
        out (RegData),a
        ld a,c
        out (RegData),a
        ld a,d
        out (RegData),a
        ld a,h
        out (RegData),a
        xor a
        out (RegData),a
        out (RegData),a
        ld a,e
        out (RegData),a
        ld a,b
        out (RegData),a
        ld hl,JumpCommand
        ld bc,00d63h
        otir
        ret
; LMMM: HD = source Y, BE = destination Y. Limit the transfer to one
; 256x16 P1 strip (2 KiB). Always set both dimensions and the A-only mask.
; In sheet 12 the chassis ends at $317FF and the first tree starts at $31800.
JumpCommand: db 0,1,16,0,0,12,255,0,0,0,0,0,040h

TreesStep:
        ld a,(Stage)
        cp 1
        jr z,TreeMap
        cp 4
        ret nz
TreeMap:
        ld a,ActorLogicBank
        ld (BankReg),a
        jp TreeTick
TreeAward:
        call ScoreSpecial10k
        call AudioTreeHit
        jp HeliRestoreBank
TreeCrash:
        call ImpactCrashPlayer
        jp HeliRestoreBank
TreeCrashTraffic:
        call ImpactWreckCar
        jp HeliRestoreBank
