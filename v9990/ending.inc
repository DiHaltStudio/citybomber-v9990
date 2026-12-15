; During the automatic airplane sequence retain one P1 map on screen while
; the other half of the 64-row name table receives its changes. The patterns
; sit at $10000..$2ffff beneath the fixed sprite sheet.
EndingBank    equ 0c0c0h
EndingPointer equ 0c0c1h
EndingPage    equ 0c0c3h
EndingDivider equ 0c0c4h
EndingDone    equ 0c0c5h
EndingNewColors equ 0d160h          ; palette switched with its page during VBlank
EndingColors    equ EndingNewColors+1

EndingLoad:
        ld a,(Stage)
        cp 4
        ret nz
        ld a,1
        ld hl,0
        call SetAddress
        ld hl,EndingTilesChunks
        jp UploadChunks

OpeningStart:
        call ScreenOff
        call PanelSelect
        call 08021h                ; remove the title's high score from plane B
        ld a,1
        ld hl,0
        call SetAddress
        ld hl,OpeningTilesChunks
        call UploadChunks
        ld a,OpeningStreamBank
        ld hl,OpeningStreamPtr
        jr CineBegin
EndingStart:
        call ScreenOff
        ld a,EndingStreamBank
        ld hl,EndingStreamPtr
CineBegin:
        ld (EndingBank),a
        ld (EndingPointer),hl
        call HideSprites
        ld a,8                     ; plane A uses cinematic palette 0, plane B uses HUD palette 2
        call SelectPal             ; the title leaves plane A on palette 3
        call ResetScroll
        xor a
        ld (EndingDone),a
        ld (EndingDivider),a
        ld (EndingNewColors),a
        ld a,1
        ld (EndingPage),a
        call EndingStep
        call WaitFreshBlank
        call EndingPresent
        jp ShowScene

EndingPresent:
        ld a,(EndingNewColors)
        or a
        jr z,EndingScroll
        xor a
        ld (EndingNewColors),a
        ld a,14
        out (RegSelect),a
        xor a
        out (RegData),a
        ld hl,EndingColors
        ld bc,03061h
        otir
EndingScroll:
        ld a,17
        out (RegSelect),a
        xor a
        out (RegData),a
        ld a,(EndingPage)
        out (RegData),a
        ret

EndingStep:
        ld a,(EndingDone)
        or a
        ret nz
        ld a,(EndingDivider)
        sub 1
        ld (EndingDivider),a
        ret nc
        ld a,3
        ld (EndingDivider),a
        ld a,(EndingPage)
        xor 1
        ld (EndingPage),a
        add a,a
        add a,a
        add a,a
        add a,a
        or 0c0h
        ld d,a                    ; high byte of inactive names in $7c000
        ld a,(EndingBank)
        ld (BankReg),a
        ld hl,(EndingPointer)
EndingRun:
        ld a,(hl)
        inc hl
        or a
        jr z,EndingFrameDone
        cp 252
        jr nc,EndingCommand
        ld b,a
        ld c,Vram
        ld a,(hl)
        inc hl
        ld e,a
        xor a
        out (RegSelect),a
        ld a,e
        out (RegData),a
        ld a,(hl)
        inc hl
        or d
        out (RegData),a
        ld a,7
        out (RegData),a
        otir
        jr EndingRun
EndingCommand:
        cp 255
        jr z,EndingBlack
        cp 254
        jr z,EndingNextBank
        cp 253
        jr z,EndingFinished
        push de                    ; 252: stage 48 palette bytes for the flip
        ld de,EndingColors
        ld bc,48
        ldir
        pop de
        ld a,1
        ld (EndingNewColors),a
        jr EndingRun
EndingNextBank:
        ld a,(EndingBank)
        inc a
        ld (EndingBank),a
        ld (BankReg),a
        ld hl,08000h
        jr EndingRun
EndingBlack:
        ; Keep the VGM running under black until the next scene. ScreenOff
        ; preserves HL and changes only R8.DSP at a fresh vertical retrace.
        call ScreenOff
        ld a,(hl)
        inc hl
        ld (EndingDivider),a
EndingFrameDone:
        ld (EndingPointer),hl
        ret
EndingFinished:
        ld a,(EndingPage)          ; keep the last published animation frame
        xor 1
        ld (EndingPage),a
        ld a,1
        ld (EndingDone),a
        ret
