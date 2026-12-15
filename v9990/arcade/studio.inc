; DiHalt Studio ident from the Xybots BP6 cartridge. Boot enters with DI and
; page 2 mapped to the cartridge. This code and the 50 Hz score run from RAM.
; Both the V9990 and MoonSound uploads may change the ASCII16 bank underneath.
        include "studio-size.inc"
StudioOpening:
        ; The original MSX text screen is still active at this point.
        ; Check bank 255 before changing the video output or loading assets.
        ld a,255
        ld (BankReg),a
        ld hl,0bff0h
        ld de,StudioBankSignature
        ld b,StudioBankSignatureEnd-StudioBankSignature
StudioCheckBank:
        ld a,(de)
        cp (hl)
        jr nz,StudioBadBank
        inc hl
        inc de
        djnz StudioCheckBank
        call StudioStart
        ; StudioFinished leaves the display off and the audio silenced.
        ld a,6
        out (RegSelect),a
        ld a,097h                 ; B3 BD16, 512 pixels per line
        out (RegData),a
        ld a,6                    ; even/odd fields, interlace, 424 lines
        out (RegData),a
        ld a,13
        out (RegSelect),a
        xor a                     ; GRB555, no palette offset
        out (RegData),a
        call WaitFreshBlank
        ld a,14
        out (RegSelect),a
        xor a
        out (RegData),a           ; entry zero is also the border
        out (061h),a
        out (061h),a
        out (061h),a
        ld hl,0
        call SetAddress
        call CoverUpload
        call ScreenOn
CoverWait:
        call WaitFreshBlank
        call CoverKeys
        ld a,c
        or a
        jr z,CoverWait
        ld a,e
        ld (TimeBonusCheat),a
CoverRelease:
        call WaitFreshBlank
        call CoverKeys
        ld a,c
        or e
        jr nz,CoverRelease
        jp ScreenOff

StudioBadBank:
        ld hl,StudioBankError
StudioBankPrint:
        ld a,(hl)
        or a
        jr z,StudioBankHalt
        inc hl
        push hl
        call 000a2h               ; CHPUT while the MSX boot screen owns video
        pop hl
        jr StudioBankPrint
StudioBankHalt:
        di
        halt
        jr StudioBankHalt
StudioBankSignature: db "CITYBOMBER4M"
StudioBankSignatureEnd:
StudioBankError:
        db 13,10,13,10,"ASCII16 BANK 255 READ FAILED",13,10
        db "CHECK 4 MB MAPPER / FLASH IMAGE",0

; Scan the keyboard directly while DI. Return other pressed keys ORed
; in C and the F1 bit in E. F1 alone keeps the cover in view.
CoverKeys:
        ld a,6
        call KeyRow
        ld e,a
        and 0dfh
        ld c,a
        ld a,e
        and 020h
        ld e,a
        ld d,10
CoverScan:
        ld a,d
        cp 6
        jr z,CoverNextRow
        call KeyRow
        or c
        ld c,a
CoverNextRow:
        dec d
        jp p,CoverScan
        ret

        include "cover-chunks.inc"
; Display off, DI, Z80. Stream exactly 1024 bytes per scanline to port 60h.
; The SAT buffer is unused until P1 takes over. Reuse it for both margins.
CoverMargin equ 512-CoverWidth
        assert CoverMargin > 0 && CoverMargin < 256
        assert CoverWidth*2 > 512 && CoverWidth*2 < 768
CoverUpload:
        ld hl,SatBuffer
        ld de,SatBuffer+1
        ld bc,CoverMargin-1
        ld (hl),0
        ldir
        ld hl,CoverChunks
        ld c,Vram
CoverNextBank:
        ld a,(hl)
        or a
        ret z
        ld (BankReg),a
        inc hl
        ld a,(hl)                  ; count of complete rows in this bank
        inc hl
        ld e,(hl)
        inc hl
        ld d,(hl)
        inc hl
        push hl
        ex de,hl
CoverRow:
        call CoverBlack
        otir                       ; B=0 after OTIR, 256 bytes twice
        otir
        ld b,CoverWidth*2-512
        otir
        call CoverBlack
        dec a
        jr nz,CoverRow
        pop hl
        jr CoverNextBank
CoverBlack:
        push hl
        ld hl,SatBuffer
        ld b,CoverMargin
        otir
        pop hl
        ret

StudioStart:
        ld a,2
        out (067h),a
        xor a
        out (067h),a
        out (06fh),a                 ; select the V9990 signal on a physical GFX9000
        ld a,6
        out (RegSelect),a
        ld hl,StudioRegisters
        ld bc,00463h
        otir
        ld a,13
        out (RegSelect),a
        ld b,8
        otir
        call WaitFreshBlank
        ld hl,StudioPalette
        ld bc,03061h
        otir
        xor a
        ld hl,0
        call SetAddress
        ld a,StudioBitmapBank
        ld hl,StudioBitmapPtr
        ld d,StudioBitmapPages
        ld c,Vram
        call StudioUpload

        xor a
        ld (StudioHasAudio),a
        ld (StudioDivider),a
        call AudioDetectOPL4
        ld ix,240                    ; four seconds without a MoonSound
        jr nz,StudioShow
        call StudioSilence
        ld de,0211h                  ; enable external wave memory with RAM headers
        call AudioWave
        ld de,0320h
        call AudioWave
        ld de,0400h
        call AudioWave
        ld de,0500h
        call AudioWave
        call AudioBus
        ld a,6
        out (07eh),a
        ld a,StudioWavesBank
        ld hl,StudioWavesPtr
        ld d,StudioWavePages
        ld c,07fh
        call StudioUpload
        ld de,0210h
        call AudioWave
        ld de,0f800h
        call AudioWave
        inc d
        call AudioWave
        ld hl,StudioScore
        ld (StudioPosition),hl
        ld a,1
        ld (StudioHasAudio),a
        ld ix,600                    ; ten seconds, 500 score ticks
StudioShow:
        call ScreenOn
StudioField:
        call WaitFreshBlank
        ld hl,StudioDivider
        inc (hl)
        ld a,(hl)
        cp 6
        jr c,StudioPlayField
        ld (hl),0                    ; NTSC: five 50 Hz score ticks per six fields
        jr StudioNextField
StudioPlayField:
        ld a,(StudioHasAudio)
        or a
        call nz,StudioTick
StudioNextField:
        dec ix
        push ix
        pop hl
        ld a,h
        or l
        jr nz,StudioField
StudioFinished:
        ; Field 240/600 is the quiet sixth field. VR is already fresh.
        ld a,0c8h
        out (RegSelect),a
        in a,(RegData)
        and 07fh
        out (RegData),a
        ld a,(StudioHasAudio)
        or a
        ret z
        jp StudioSilence

; A = first ASCII16 bank, HL = first page-aligned address, D = 256-byte
; pages, C = destination port. OTIR meets the wave data-port write spacing.
StudioUpload:
        ld e,a
StudioUploadBank:
        ld (BankReg),a
StudioUploadPage:
        ld b,0
        otir
        dec d
        ret z
        ld a,h
        cp 0c0h
        jr c,StudioUploadPage
        ld h,080h
        inc e
        ld a,e
        jr StudioUploadBank

StudioTick:
        ld hl,(StudioPosition)
        ld b,(hl)
        inc hl
        ld a,b
        or a
        jr z,StudioTickDone
StudioWrite:
        ld d,(hl)
        inc hl
        ld e,(hl)
        inc hl
        call AudioWave               ; observes LD while the YMF278B fetches headers
        djnz StudioWrite
StudioTickDone:
        ld (StudioPosition),hl
        ret

StudioSilence:
        ld de,0f83fh                 ; mute both mixers before damping and handoff
        call AudioWave
        inc d
        call AudioWave
        ld de,06840h
StudioDamp:
        call AudioWave
        inc d
        ld a,d
        cp 080h
        jr nz,StudioDamp
        ld de,0b000h
StudioFMOff:
        call AudioFM
        ld c,0c6h
        call AudioOut
        inc d
        ld a,d
        cp 0b9h
        jr nz,StudioFMOff
        ret

StudioRegisters:
        db 081h,0,042h,0              ; B1, NTSC, 4 bpp, display/cursors off, no IRQ
        db 0,0,0,0,0,0,0,0          ; palette 0, white border (entry 0), zero scroll
StudioHasAudio: db 0
StudioDivider: db 0
StudioPosition: dw 0
StudioPalette: incbin "studio-palette.bin"
StudioScore: incbin "studio-score.bin"
