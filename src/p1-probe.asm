        org 04000h
        db "AB"
        dw Boot
        ds 12,0

Vram        equ 060h
Palette     equ 061h
RegData     equ 063h
RegSelect   equ 064h
IrqFlags    equ 066h
System      equ 067h
Keyboard    equ 0a9h
PpiC        equ 0aah

; Working RAM. Fixed locations also expose the measurements to openMSX.
Camera      equ 0c000h       ; word; world y modulo 512
FrameCount  equ 0c002h       ; word
LateCount   equ 0c004h       ; word; next VBlank arrived during update
Credit      equ 0c006h
Running     equ 0c007h
Keys        equ 0c008h
Pressed     equ 0c009h
OldKeys     equ 0c00ah
PlayerX     equ 0c00bh
ViewMode    equ 0c00ch       ; 0: 204 + 8, 1: 196 + 16
Rate        equ 0c00dh
SpriteCount equ 0c00eh
TrafficY    equ 0c00fh
HitNow      equ 0c010h
HitPrevious equ 0c011h
HitCount    equ 0c012h
ViewOffset  equ 0c013h
PlayerLine  equ 0c014h
HudBuffer   equ 0c020h
SatBuffer   equ 0c060h

Boot:
        di
        ld sp,0f300h
        xor a
        ld (Camera),a
        ld hl,Camera
        ld de,Camera+1
        ld bc,20
        ldir
        ld a,120
        ld (PlayerX),a
        ld a,2
        out (System),a
        xor a
        out (System),a
        ld hl,SetupRegs
        ld b,28
        ld a,6
        out (RegSelect),a
SetupLoop:
        ld a,(hl)
        out (RegData),a
        inc hl
        djnz SetupLoop
        ld a,14
        out (RegSelect),a
        xor a
        out (RegData),a
        ld hl,Colors
        ld b,48
PaletteLoop:
        ld a,(hl)
        out (Palette),a
        inc hl
        djnz PaletteLoop

        xor a
        ld hl,0
        call Address
        ld hl,RoadPatterns
        ld bc,1024
        call Upload
        ld a,4
        ld hl,0
        call Address
        ld hl,HudPatterns
        ld bc,3072
        call Upload
        ld a,7
        ld hl,0c000h
        call Address
        ld hl,NameA
        ld bc,8192
        call Upload
        ld a,7
        ld hl,0e000h
        call Address
        ld bc,8192
        call ClearVram
        ld hl,NameB
        ld b,6
WriteNameB:
        push bc
        ld a,(hl)
        inc hl
        push hl
        ld h,0
        ld l,a
        add hl,hl
        add hl,hl
        add hl,hl
        add hl,hl
        add hl,hl
        add hl,hl
        add hl,hl
        ld de,0e000h
        add hl,de
        ld a,7
        call Address
        pop hl
        ld bc,64
        call Upload
        pop bc
        djnz WriteNameB
        ld a,3
        ld hl,0
        call Address
        ld hl,SpritePatterns
        ld bc,2048
        call Upload
        ld a,3
        ld hl,0fe00h
        call Address
        ld b,128
HideSat:
        ld a,224
        out (Vram),a
        xor a
        out (Vram),a
        out (Vram),a
        ld a,16
        out (Vram),a
        djnz HideSat
        ld hl,HudRow
        ld de,HudBuffer
        ld bc,64
        ldir
        call SetView
        ld a,8
        out (RegSelect),a
        ld a,082h
        out (RegData),a
        ld a,7
        out (IrqFlags),a

Main:
        in a,(IrqFlags)
        rra
        jr nc,Main
        ld a,1
        out (IrqFlags),a
        ld hl,(FrameCount)
        inc hl
        ld (FrameCount),hl
        call ReadKeys
        ld a,(Running)
        or a
        jr nz,Drive
        call CheckStart
        jr Render
Drive:
        call Update
        call WriteScroll
        call WriteSat
Render:
        call WriteHud
        in a,(IrqFlags)
        rra
        jr nc,Main
        ld hl,(LateCount)
        inc hl
        ld (LateCount),hl
        jr Main

ReadKeys:
        ld a,8
        call ReadRow
        ld (Keys),a
        ld hl,OldKeys
        ld b,(hl)
        ld (hl),a
        ld c,a
        ld a,b
        cpl
        and c
        ld (Pressed),a
        ret

ReadRow:
        ld b,a
        in a,(PpiC)
        and 0f0h
        or b
        out (PpiC),a
        in a,(Keyboard)
        cpl
        ret

CheckStart:
        ld a,(Pressed)
        bit 0,a
        jr z,EnterKey
        ld a,(Credit)
        cp 9
        jr nc,EnterKey
        inc a
        ld (Credit),a
EnterKey:
        ld a,7
        call ReadRow
        bit 7,a
        ret z
        ld a,(Credit)
        or a
        ret z
        dec a
        ld (Credit),a
        ld a,1
        ld (Running),a
        ; Clear just the three title rows, well outside the fixed HUD.
        ld a,7
        ld hl,0e500h
        call Address
        ld bc,640
ClearVram:
        xor a
        out (Vram),a
        dec bc
        ld a,b
        or c
        jr nz,ClearVram
        ret

Update:
        ld a,(Pressed)
        bit 1,a
        jr z,MovePlayer
        ld a,(ViewMode)
        xor 1
        ld (ViewMode),a
        call SetView
MovePlayer:
        ld hl,PlayerX
        ld a,(Keys)
        bit 4,a
        jr z,MoveRight
        ld a,(hl)
        cp 20
        jr c,MoveRight
        sub 3
        ld (hl),a
MoveRight:
        ld a,(Keys)
        bit 7,a
        jr z,SetRate
        ld a,(hl)
        cp 218
        jr nc,SetRate
        add a,3
        ld (hl),a
SetRate:
        ld a,(Keys)
        bit 5,a
        ld a,4
        jr z,Advance
        ld a,8
Advance:
        ld (Rate),a
        ld e,a
        srl a
        ld hl,TrafficY
        add a,(hl)
        ld (hl),a
        ld d,0
        ld hl,(Camera)
        or a
        sbc hl,de
        ld a,h
        and 1
        ld h,a
        ld (Camera),hl
        ret

SetView:
        ld a,21
        out (RegSelect),a
        ld a,(ViewMode)
        or a
        jr nz,LargeHud
        ld a,252
        out (RegData),a
        ld a,1
        out (RegData),a
        xor a
        ld (ViewOffset),a
        ld a,156
        ld (PlayerLine),a
        ret
LargeHud:
        ld a,4
        out (RegData),a
        xor a
        out (RegData),a
        ld a,8
        ld (ViewOffset),a
        ld a,148
        ld (PlayerLine),a
        ret

WriteScroll:
        ld a,17
        out (RegSelect),a
        ld hl,(Camera)
        ld a,(ViewOffset)
        ld e,a
        ld d,0
        add hl,de
        ld a,l
        out (RegData),a
        ld a,h
        out (RegData),a
        ret

WriteSat:
        xor a
        ld (HitNow),a
        ld hl,SatBuffer
        ld a,(PlayerLine)
        ld (hl),a
        inc hl
        xor a
        ld (hl),a
        inc hl
        ld a,(PlayerX)
        ld (hl),a
        inc hl
        ld (hl),0
        inc hl
        ld a,(Keys)
        bit 6,a
        jr nz,StressSat
        ld a,12
        ld (SpriteCount),a
        ld b,11
        ld e,20
        ld a,(TrafficY)
        ld d,a
NormalTraffic:
        ld a,(ViewOffset)
        ld c,a
        ld a,d
        sub c
        cp 188
        jr nc,InvisibleTraffic
        call CheckCollision
        ld (hl),a
        xor a
        jr TrafficRecord
InvisibleTraffic:
        ld (hl),224
        ld a,16
TrafficRecord:
        inc hl
        ld (hl),1
        inc hl
        ld (hl),e
        inc hl
        ld (hl),a
        inc hl
        ld a,e
        add a,17
        ld e,a
        ld a,d
        add a,29
        ld d,a
        djnz NormalTraffic
        ld b,5
HideTail:
        ld (hl),224
        inc hl
        ld (hl),0
        inc hl
        ld (hl),0
        inc hl
        ld (hl),16
        inc hl
        djnz HideTail
        call UpdateHits
        jr PublishSat
StressSat:
        ld a,17
        ld (SpriteCount),a
        ld b,16
        ld e,8
StressTraffic:
        ld a,(PlayerLine)
        ld (hl),a
        inc hl
        ld (hl),1
        inc hl
        ld (hl),e
        inc hl
        ld (hl),0
        inc hl
        ld a,e
        add a,15
        ld e,a
        djnz StressTraffic
        ; Distinct marker is the 17th record on the player's scanline.
        dec hl
        dec hl
        dec hl
        ld (hl),2
PublishSat:
        ld a,3
        ld hl,0fe00h
        call Address
        ld hl,SatBuffer
        ld bc,68
        jp Upload

; A = traffic y and E = traffic x. Restore y for the SAT record.
CheckCollision:
        push af
        ld c,a
        ld a,(PlayerLine)
        sub c
        add a,10
        cp 21
        jr nc,Outside
        ld a,(PlayerX)
        sub e
        add a,9
        cp 19
        jr nc,Outside
        ld a,1
        ld (HitNow),a
Outside:
        pop af
        ret

UpdateHits:
        ld hl,HitPrevious
        ld a,(HitNow)
        ld c,(hl)
        ld (hl),a
        or a
        ret z
        ld a,c
        or a
        ret nz
        ld hl,HitCount
        ld a,(hl)
        cp 9
        ret nc
        inc (hl)
        ret

WriteHud:
        ld a,(Credit)
        add a,32
        ld (HudBuffer+4),a
        ld a,(Rate)
        add a,32
        ld (HudBuffer+10),a
        ld a,(ViewMode)
        or a
        ld hl,View204
        jr z,HudHeight
        ld hl,View196
HudHeight:
        ld de,HudBuffer+16
        ld bc,6
        ldir
        ld hl,Sprites12
        ld a,(SpriteCount)
        cp 17
        jr nz,HudSprites
        ld hl,Sprites17
HudSprites:
        ld de,HudBuffer+30
        ld bc,4
        ldir
        ld hl,(LateCount)
        ld a,h
        or l
        jr z,HudLate
        ld a,1
HudLate:
        add a,32
        ld (HudBuffer+44),a
        ld a,(HitCount)
        add a,32
        ld (HudBuffer+56),a
        ld a,7
        ld hl,0ec80h
        call Address
        ld hl,HudBuffer
        ld bc,64
        jp Upload

Address:
        ld e,a
        xor a
        out (RegSelect),a
        ld a,l
        out (RegData),a
        ld a,h
        out (RegData),a
        ld a,e
        out (RegData),a
        ret

Upload:
        ld a,(hl)
        out (Vram),a
        inc hl
        dec bc
        ld a,b
        or c
        jr nz,Upload
        ret

; R6-R33: P1, 60 Hz, 512 KiB, display enabled after the upload.
; Priority split leaves the middle and bottom free for the stationary plane.
SetupRegs:
        db 1,0,2,1,0,0,0,0,0,0,077h
        db 0,0,0,0,0,0,0,0,12,0,13,0
        db 0,0,0,0,0
Colors:
        db 2,3,6, 3,7,8, 25,31,30, 11,12,13
        db 16,19,19, 18,23,24, 14,19,23, 10,13,18
        db 6,11,19, 9,13,24, 19,21,20, 12,14,14
        db 14,17,15, 27,10,5, 21,24,30, 30,31,31
View204: db 34,0,32,0,36,0
View196: db 33,0,41,0,38,0
Sprites12: db 33,0,34,0
Sprites17: db 33,0,39,0
RoadPatterns:   incbin "road.bin"
HudPatterns:    incbin "hud.bin"
NameA:          incbin "map-a.bin"
NameB:          incbin "map-b.bin"
SpritePatterns: incbin "sprites.bin"
HudRow:         incbin "hud-row.bin"
        ds 08000h-$,0ffh
