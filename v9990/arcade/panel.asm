; Banked P1 presentation for the World results and stage launch. The cartridge
; calls this bank only after selecting it in the ASCII16 upper window.
        org 08000h
        jp FontLoad
        jp StartSignal
        jp SignalStep
        jp Results
        jp Erase
        jp ShieldTime
        jp GameOver
        jp TitleColors
        jp BootScreen
        jp BootCpuEnable
        jp TitleScore
        jp ClearTitleScore
        db "   LAP CLEAR       BONUS 00 00  " ; $8024, airport with time cheat
        jp ClearBootHud           ; $8044
PanelColors equ 08800h
PanelTiles  equ PanelColors+24
TitleColorFrames equ PanelTiles+8192+5120
Tokens      equ 0cfd0h
Layout      equ 0cfc0h
Ticks       equ 0cfc1h
Table       equ 0cfc2h
Side        equ 0cfc4h
GlyphBase   equ 0cfc5h
TextPtr     equ 0cfc7h
RowY        equ 0cfc9h
ColX        equ 0cfcah
Offset      equ 0cfcbh
Remaining   equ 0cfcch
SignalPrev  equ 0cfcdh
NextClock   equ 0cfech
Phase       equ 0c001h
Frames      equ 0c00dh
BootCpuMode equ 0c013h
MSXVER      equ 0002dh
CHGCPU      equ 00180h
SNSMAT      equ 00141h
CLIKSW      equ 0f3dbh
Stage       equ 0c080h
StageClock  equ 0c160h
CarrySecs   equ 0c164h
CarryCents  equ 0c165h
GateTicks   equ 0c166h
Lap         equ 0c168h
ScoreHigh   equ 0c1c4h
BonusPoints equ 0c1c8h
FinalClock  equ 0c1cch
StageKills  equ 0c1d2h
LapClock    equ 0c1d6h
ResultPrevious equ 0cff0h
BonusColumn equ 0cff2h

FontLoad:
        ld a,4
        ld hl,00c00h                 ; plane B, tile 96 (first 96 used by HUD)
        call SetVRAM
        ld hl,PanelTiles
        ld d,32
        call FontBlocks
        ld a,4
        ld hl,06000h                ; plane B, tile 768 after the progress gauge
        call SetVRAM
        ld hl,PanelTiles+8192
        ld d,20
        call FontBlocks
        xor a
        ld (Layout),a
        ret
FontBlocks:
        ld c,060h
FontBlock:
        ld b,0
        otir
        dec d
        jr nz,FontBlock
        ret
Colors:
        call 04010h                 ; fresh V9990 vertical retrace in fixed bank
        ld a,14
        out (064h),a
        ld a,140                    ; bank 2, inks 3..10. Preserve the HUD inks.
        out (063h),a
        ld hl,PanelColors
        ld bc,01861h
        otir
        ret
StartSignal:
        call Erase
        call Colors
        ld a,46                     ; stage music to control on the 68000
        ld (Ticks),a
        ld a,6
        ld (Phase),a
        jp DrawSignal
SignalStep:
        ld hl,Ticks
        dec (hl)
        ld a,(hl)
        or a
        ret z                       ; caller installs the active race state
        call DrawSignal
        ld a,1
        or a
        ret
DrawSignal:
        ld a,(Ticks)
        ld hl,SignalFrames
SignalFind:
        cp (hl)
        jr nc,SignalFound
        inc hl
        inc hl
        inc hl
        inc hl
        jr SignalFind
SignalFound:
        ld a,(Layout)
        cp (hl)
        ret z
        or a
        jr z,SignalPlace
        push hl
        ld hl,(SignalPrev)
        call SignalGeometry
        ld hl,SignalSpaces          ; erase only the seven previous glyphs
        call RedFont
        pop hl
SignalPlace:
        ld (SignalPrev),hl
        ld a,(hl)
        ld (Layout),a
        call SignalGeometry
        push af
        push de
        ld hl,StageClock
        call ClockTokens
        pop de
        pop af
        call RedFont
        ld hl,TimeLabel
        ld de,00d05h
        jp BlueLine

SignalGeometry:
        inc hl
        ld d,(hl)
        inc hl
        ld e,(hl)
        inc hl
        ld a,(hl)
        ret
SignalSpaces: db 254,254,254,254,254,254,254,255

; Ticks remaining, row, column, red font. The arcade holds the large
; digits, then reduces their size as they travel up. TIME stays at 16px.
SignalFrames:
        db 34,18,5,4
        db 29,16,5,4
        db 24,14,5,3
        db 20,12,5,3
        db 16,10,9,2
        db 12,8,9,2
        db 8,6,9,1
        db 5,5,9,1
        db 1,4,12,0

; HL is the fixed-bank StageTimes table. While a time tally is rolling,
; draw the player's BCD values. The following panel previews the new limit.
Results:
        ld (Table),hl
        ld hl,(GateTicks)
        ld de,437                    ; first clock at gate +67, airport +860
        or a
        sbc hl,de
        ret nc
        ld hl,(GateTicks)
        ld de,240
        or a
        sbc hl,de
        jp c,ShowNext
        ld a,(Layout)
        cp 4
        jr z,ResultActive
        ld a,4
        call SetLayout
        ld hl,0
        ld (ResultPrevious),hl
        ld a,255
        ld (BonusColumn),a
        call DrawLap
ResultActive:
        ld hl,(GateTicks)
        ld de,335
        or a
        sbc hl,de
        jr c,ResultZoom
        ; BONUS travels in from the right at two original pixels per tick.
        srl h
        rr l
        srl h
        rr l
        ld a,l
        add a,4
        ld hl,BonusColumn
        cp (hl)
        jr z,ResultSmallClock
        ld (hl),a
        call DrawBonus
ResultSmallClock:
        xor a
        jr ResultClockPose
ResultZoom:
        ld hl,(GateTicks)
        ld a,79                     ; low byte of 335
        sub l
        cp 32
        jr c,ResultClockPose
        ld a,32
ResultClockPose:
        ld hl,ResultFrames
ResultFind:
        cp (hl)
        jr nc,ResultFound
        inc hl
        inc hl
        inc hl
        inc hl
        jr ResultFind
ResultFound:
        ld de,(ResultPrevious)
        ld a,e
        cp l
        jr nz,ResultMove
        ld a,d
        cp h
        jr z,ResultDrawTime
ResultMove:
        ld (ResultPrevious),hl
        ld a,d
        or e
        jr z,ResultDrawTime
        push hl
        ex de,hl
        call SignalGeometry
        ld hl,SignalSpaces
        call RedFont
        pop hl
ResultDrawTime:
        call SignalGeometry
        push af
        push de
        ld hl,StageClock
        ld a,(Phase)
        cp 4
        jr nz,ResultTime
        ld hl,FinalClock
ResultTime:
        call ClockTokens
        pop de
        pop af
        call RedFont
        ld hl,(GateTicks)
        ld de,335
        or a
        sbc hl,de
        ret nc
        ld a,4
DrawBonus:
        push af
        ld hl,BonusLabel
        ld de,Tokens
        ld bc,6
        ldir
        ld hl,BonusPoints+1
        ld b,3
BonusDigits:
        ld a,(hl)
        call Pair
        inc hl
        djnz BonusDigits
        ld a,254                    ; erase the trailing tile as BONUS moves left
        call Token
        ld a,255
        ld (de),a
        ld hl,Tokens+6
        ld b,5
BonusBlanks:
        ld a,(hl)
        or a
        jr nz,BonusReady
        ld (hl),254
        inc hl
        djnz BonusBlanks
BonusReady:
        ld hl,Tokens
        pop af
        ld e,a
        ld d,22
        jp BlueLine

; Increasing type sizes follow the 32 native $1abe2 updates. Names are
; positioned on the P1 tile grid, leaving the two live HUD rows clear.
ResultFrames:
        db 31,17,5,4
        db 27,16,5,4
        db 23,14,5,3
        db 19,12,5,3
        db 15,10,9,2
        db 11,8,9,1
        db 7,7,9,1
        db 3,5,11,0
        db 0,4,12,0

ShowNext:
        ld hl,(GateTicks)
        ld a,l
        cp 129
        jp c,Erase
        cp 210
        ld a,5
        jr nc,NextLayout
        inc a
NextLayout:
        ld hl,Layout
        cp (hl)
        ret z
        call SetLayout
        call DrawLap
        ld hl,NextLabel
        ld de,00807h
        call BlueLine
        ld a,(Stage)
        inc a
        ld b,a
        ld a,(Lap)
        ld c,a
        ld a,b
        cp 5
        jr c,NextIndex
        ld b,0
        ld a,c
        cp 7
        jr nc,NextIndex
        inc c
NextIndex:
        ld a,c
        add a,a
        add a,a
        add a,c
        add a,b
        add a,a
        ld e,a
        ld d,0
        ld hl,(Table)
        add hl,de
        ld b,(hl)
        inc hl
        ld d,(hl)
        ld e,0
        ld a,(Layout)
        cp 6
        jr nz,NextTime
        ld a,(CarryCents)
        ld e,a
        ld a,(CarrySecs)
        call 04013h               ; common BCD minutes and seconds addition
        ld d,a
NextTime:
        ld a,b
        ld (NextClock),a
        ld a,d
        ld (NextClock+1),a
        ld a,e
        rrca
        rrca
        rrca
        rrca
        ld b,a
        and 15
        ld (NextClock+2),a
        ld a,b
        and 0f0h
        ld (NextClock+3),a
        ld hl,NextClock
        call ClockTokens
        ld de,01105h
        call RedLine
        ld a,(Layout)
        cp 6
        ret nz
        ld hl,EquationLabel
        ld de,00c03h
        call SmallLine
        ld hl,EquationValues
        ld de,Tokens
        ld bc,EquationEnd-EquationValues
        ldir
        ld de,Tokens+2
        ld a,(StageKills)
        call Pair
        ld de,Tokens+19
        ld a,(CarrySecs)
        call Pair
        ld de,Tokens+22
        ld a,(CarryCents)
        rrca
        rrca
        rrca
        rrca
        and 15                    ; $1b1e6 displays tenths on the equation line
        call Token
        ld hl,Tokens+2
        call SmallBlankTens
        ld hl,Tokens+19
        call SmallBlankTens
        ld hl,Tokens
        ld de,00e03h
        jp SmallLine
SmallBlankTens:
        ld a,(hl)
        or a
        ret nz
        ld (hl),254
        ret

DrawLap:
        ld hl,LapLabel
        ld de,Tokens
        ld bc,4
        ldir
        ld a,(LapClock)
        call Token
        ld a,10
        call Token
        ld a,(LapClock+1)
        call Pair
        ld a,10
        call Token
        ld a,(LapClock+2)
        call Pair
        ld a,255
        ld (de),a
        ld hl,Tokens
        ld de,00513h               ; LAP stays below and to the right of the small clock
SmallLine:
        push hl
        ld a,d
        ld h,a
        ld l,0
        srl h
        rr l
        ld a,e
        add a,a
        or l
        ld l,a
        set 7,h
        set 6,h
        set 5,h
        ld a,7
        call SetVRAM
        pop hl
SmallChar:
        ld a,(hl)
        inc hl
        cp 255
        ret z
        ld de,0
        cp 254
        jr z,SmallWrite
        cp 10
        ld de,911                    ; native 8-pixel blue digits
        jr c,SmallTile
        ld de,330-10                 ; punctuation and letters
SmallTile:
        add a,e
        ld e,a
        jr nc,SmallWrite
        inc d
SmallWrite:
        ld a,e
        out (060h),a
        ld a,d
        out (060h),a
        jr SmallChar
LapLabel: db 11,12,13,254
EquationLabel:
        db 14,15,14,16,17,254,254,254,254,18,19,16,14,254,254,254
        db 20,21,15,22,23,254,18,19,16,14,255
EquationValues:
        db 254,254,0,0,254,24,254,254,254,0,26,2,27,254,254,254,25,254,254,0,0,26,0,27,255
EquationEnd:
SetLayout:
        ld hl,Layout
        cp (hl)
        ret z
        push af
        call Erase
        call Colors
        ld a,3
        ld hl,0fe00h
        call SetVRAM
        ld b,125
HideResultSprites:
        ld a,216
        out (060h),a
        xor a
        out (060h),a
        out (060h),a
        ld a,16
        out (060h),a
        djnz HideResultSprites
        pop af
        ld (Layout),a
        ret
Erase:
        ld a,(Layout)
        or a
        ret z
        xor a
        ld (Layout),a
        ; Only visible names on rows 4..23. Do not touch either live HUD row.
        ld hl,0e200h
        ld e,20
EraseRow:
        push de
        push hl
        ld a,7
        call SetVRAM
        ld b,64
        xor a
EraseByte:
        out (060h),a
        djnz EraseByte
        pop hl
        ld de,128
        add hl,de
        pop de
        dec e
        jr nz,EraseRow
        ret
ClockTokens:
        ld de,Tokens
        ld a,(hl)
        and 15
        call Token
        ld a,10
        call Token
        inc hl
        ld a,(hl)
        call Pair
        ld a,10
        call Token
        inc hl
        ld a,(hl)
        call Token
        inc hl
        ld a,(hl)
        rrca
        rrca
        rrca
        rrca
        and 15
        call Token
        ld a,255
        ld (de),a
        ld hl,Tokens
        ret
Pair:
        push af
        rrca
        rrca
        rrca
        rrca
        and 15
        call Token
        pop af
        and 15
Token:
        ld (de),a
        inc de
        ret

; A string of glyphs with 254 for space, 255 for terminator. C=side in
; tiles, DE=first row and column. Each pattern number is 16-bit in the PNT.
RedLine:
        ld a,4                      ; TIME and NEXT TIME on the results panel
RedFont:
        push hl
        ld l,a
        add a,a
        add a,l
        ld l,a
        ld h,0
        ld bc,RedFonts
        add hl,bc
        ld c,(hl)
        inc hl
        ld a,(hl)
        inc hl
        ld h,(hl)
        ld l,a
        ld (GlyphBase),hl
        pop hl
        jr LineStart
RedFonts:
        db 1
        dw 239
        db 2
        dw 768
        db 2
        dw 195
        db 3
        dw 812
        db 3
        dw 96
BlueLine:
        ld c,2
        push hl
        ld hl,250
        ld (GlyphBase),hl
        pop hl
LineStart:
        xor a
        ld (Offset),a
        ld (TextPtr),hl
        ld a,c
        ld (Side),a
        ld (Remaining),a
        ld a,d
        ld (RowY),a
        ld a,e
        ld (ColX),a
LineRow:
        ld a,(RowY)
        ld h,a
        ld l,0
        srl h
        rr l
        ld a,(ColX)
        add a,a
        or l
        ld l,a
        set 7,h
        set 6,h
        set 5,h
        ld a,7
        call SetVRAM
        ld de,(TextPtr)
LineChar:
        ld a,(de)
        inc de
        cp 255
        jr z,LineEnd
        ld c,a
        ld a,(Side)
        ld b,a
        ld a,c
        cp 254
        jr z,LineSpace
        ld l,a
        ld h,0
        ld a,b
        dec a
        jr z,LineBase
        add hl,hl
        add hl,hl
        dec a
        jr z,LineBase
        add hl,hl
        ld a,l
        add a,c
        ld l,a
LineBase:
        push de
        ld de,(GlyphBase)
        add hl,de
        ld a,(Offset)
        add a,l
        ld l,a
        jr nc,LineCarry
        inc h
LineCarry:
        pop de
LineTile:
        ld a,l
        out (060h),a
        ld a,h
        out (060h),a
        inc hl
        djnz LineTile
        jr LineChar
LineSpace:
        xor a
LineBlank:
        out (060h),a
        out (060h),a
        djnz LineBlank
        jr LineChar
LineEnd:
        ld hl,Remaining
        dec (hl)
        ret z
        ld hl,RowY
        inc (hl)
        ld hl,Offset
        ld a,(Side)
        add a,(hl)
        ld (hl),a
        jr LineRow
SetVRAM:
        ld b,a
        xor a
        out (064h),a
        ld a,l
        out (063h),a
        ld a,h
        out (063h),a
        ld a,b
        out (063h),a
        ret

; M_9790 places two 16x16 digits over the upper centre of the road.
; C=0 erases the overlay, C=1..61 draws 00..60. Plane B uses palette 3.
ShieldTime:
        ld hl,0e11ch                 ; B name row 2, column 14
        ld a,7
        call SetVRAM
        ld a,c
        or a
        jr z,ShieldErase
        dec a
        ld d,672 & 255               ; first gray digit in the progress atlas
        cp 6
        jr nc,ShieldDecimal
        ld d,712 & 255               ; red from 05 through 00
ShieldDecimal:
        ld e,d
ShieldTens:
        cp 10
        jr c,ShieldUnits
        sub 10
        inc d
        inc d
        inc d
        inc d
        jr ShieldTens
ShieldUnits:
        add a,a
        add a,a
        add a,e
        ld e,a
        call ShieldRow
        ld hl,0e19ch                 ; B name row 3
        ld a,7
        call SetVRAM
ShieldRow:
        ld bc,00260h                 ; high byte of all the pattern numbers is 2
        repeat 2
        out (c),d
        out (c),b
        inc d
        endrepeat
        repeat 2
        out (c),e
        out (c),b
        inc e
        endrepeat
        ret
ShieldErase:
        call ShieldBlankRow
        ld hl,0e19ch
        ld a,7
        call SetVRAM
ShieldBlankRow:
        xor a
        ld b,8
ShieldBlankByte:
        out (060h),a
        djnz ShieldBlankByte
        ret
GameOver:
        ld a,1
        ld (Layout),a            ; the normal panel erase clears this row
        ld hl,0e616h             ; plane B, row 12, column 11
        ld a,7
        call SetVRAM
        ld hl,GameOverGlyphs
        ld b,9
WriteHudGlyphs:
        ld a,(hl)
        inc hl
        out (060h),a
        xor a
        out (060h),a
        djnz WriteHudGlyphs
        ret
GameOverGlyphs: db 'G'-23,'A'-23,'M'-23,'E'-23,1,'O'-23,'V'-23,'E'-23,'R'-23
TimeLabel:  db 17,18,19,15,255
BonusLabel: db 10,11,12,13,14,254
NextLabel:  db 12,15,16,17,254,17,18,19,15,255

; Plane B row 23 sits two rows above the start prompt. Use the existing
; BCD converter and centre the entire label, including the visible digits.
TitleScoreRow equ 0eb80h
TitleScore:
        call Erase
        ld hl,ScoreHigh
        ld de,Tokens
        ld b,4
TitleScorePair:
        ld a,(hl)
        inc hl
        call Pair
        djnz TitleScorePair
        ld hl,Tokens
        ld b,8
TitleScoreTrim:
        ld a,(hl)
        or a
        jr nz,TitleScoreReady
        inc hl
        djnz TitleScoreTrim
        dec hl
        inc b
TitleScoreReady:
        push hl
        push bc
        ld a,b
        and 0feh
        ld e,a
        ld d,0
        ld hl,TitleScoreRow+22      ; 32 columns less label and two spaces
        sbc hl,de                   ; AND cleared carry
        ld a,7
        call SetVRAM
        ld hl,TitleScoreLabel
        ld b,9
        call WriteHudGlyphs
        pop bc
        pop hl
        bit 0,b
        jr nz,TitleScoreDigit
        ld a,1                      ; same opaque space as the other glyphs
        out (060h),a
        xor a
        out (060h),a
TitleScoreDigit:
        ld a,(hl)
        inc hl
        add a,32
        out (060h),a
        xor a
        out (060h),a
        djnz TitleScoreDigit
        ret
TitleScoreLabel: db 'H'-23,'I'-23,1,'S'-23,'C'-23,'O'-23,'R'-23,'E'-23,1
ClearTitleScore:
        ld hl,TitleScoreRow
        ld e,1
        jp EraseRow

TitleColors:
        ld a,(Frames)
        and 63
        ld l,a
        and 3
        ret nz
        ld h,a
        ld d,h
        ld e,l
        add hl,hl
        add hl,hl
        add hl,hl
        add hl,de                 ; (frame / 4) * 36 bytes
        ld de,TitleColorFrames
        add hl,de
        in a,(065h)
        bit 6,a
        ret z                     ; a stale IRQ must never update the palette
        ld a,14
        out (064h),a
        ld a,196                  ; palette 3, start at ink 1 (4 addresses/ink)
        out (063h),a
        ld bc,02461h
        otir
        ret

BootScreen:
        ld hl,BootScores
        ld de,ScoreHigh-4
        ld bc,8
        ldir
        ld a,(MSXVER)
        cp 3
        jr nz,BootText
        ld a,4
        call SNSMAT
        and 080h                  ; R: row 4, bit 7, active low
        jr z,BootSelectZ80
        ld a,081h                 ; R800 ROM mode and TURBO LED
BootSelectZ80:
        ld (BootCpuMode),a
        ld a,080h                 ; initialize the sound wave RAM at Z80 speed
        call CHGCPU
        di
BootText:
        call 0006ch               ; INITXT
        xor a
        ld (CLIKSW),a
        call 000c3h               ; CLS
        call 00044h               ; ENASCR
        ld hl,BootCredits
        call BootPrint
        di
        ld b,02ah
        call ProbeV9990
        jr nz,BootMissing
        ld b,015h
        call ProbeV9990
        jr nz,BootMissing
        ld hl,BootFoundText
        call BootPrint
        di
        ld b,75
BootBannerField:
        in a,(099h)
        rlca
        jr nc,BootBannerField
        djnz BootBannerField
        ret
BootMissing:
        ld hl,BootMissingText
        call BootPrint
        di
        halt

ProbeV9990:
        ld a,0cfh                 ; R15 (VRAM read pointer high), no auto-increment
        out (064h),a
        ld a,b
        out (063h),a
        in a,(063h)
        and 03fh
        cp b
        ret

BootPrint:
        ld a,(hl)
        or a
        ret z
        inc hl
        push hl
        call 000a2h               ; CHPUT
        pop hl
        jr BootPrint

BootCpuEnable:
        ld a,(BootCpuMode)
        or a
        ret z
        call CHGCPU
        di
        ret

BootCredits:     db "CITY BOMBER  KONAMI 1987",13,10,"DIHALT STUDIO 2026",13,10,"v1.0",13,10,13,10,0
BootFoundText:   db "V9990 found!",0
BootMissingText: db "V9990 NOT found!",0
BootScores:      db 0,0,0,0,0,5,073h,0 ; score 0, initial record 57300
ClearBootHud:
        ld bc,8192
ClearBootByte:
        xor a
        out (060h),a
        dec bc
        ld a,b
        or c
        jr nz,ClearBootByte
        ret
        ds 08800h-$,0
