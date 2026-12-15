; Camera windows from $36C4 (qualification) and $36F4 (race).
; The arcade compares player centre with camera + 128 and pans at up to
; three pixels/tick. Keep the extra world bit: the two urban streets can
; share the same tile-ring X while being 256 pixels apart.
CameraFraction equ 0c09bh
CameraWorld    equ 0c09ch       ; 24-bit Q16.8 beginning at CameraFraction
CameraEntry    equ 0c09eh       ; next distance event
CameraMode     equ 0c0a0h
CameraMin      equ 0c0a1h
CameraMax      equ 0c0a3h

CameraReset:
        ld hl,(CourseCamX)
        ld de,(CourseCamList)
        ld (CameraWorld),hl
        ld (CameraEntry),de
        xor a
        ld (CameraFraction),a
        ld (CameraX),a
        ld (CameraMode),a
        ret

HorizontalCamera:
        call CameraTick          ; $65C4 runs before the distance event at $65EE
        ld hl,(Distance)
        ld a,(Rate)
        add a,a                 ; native logic leads the displayed road by two ticks
        ld e,a
        ld d,0
        add hl,de
        ex de,hl
        ld hl,(CameraEntry)
        ld c,(hl)
        inc hl
        ld b,(hl)
        inc hl
        ex de,hl
        or a
        sbc hl,bc
        ret c
        ex de,hl
        ld de,CameraMode
        ld bc,5
        ldir
        ld (CameraEntry),hl
        ret
CameraTick:
        ld a,(CameraMode)
        or a
        ret z
        bit 3,a
        jr nz,CameraTunnel
        bit 4,a
        jp nz,CameraChooseExit
        bit 2,a                 ; $362A: centre the driver between two bounds
        jr nz,CameraFollow
        rra                     ; $3472: optional approach to left-hand boundary
        jr nc,CameraCheckRight
        ld hl,(CameraWorld)
        ld de,(CameraMin)
        or a
        sbc hl,de
        jr c,CameraCheckRight
        ld a,h
        or a
        jr nz,CameraFollowLeft
        ld a,l
        cp 96
        jp c,CameraForceLeft
CameraFollowLeft:
        ld a,(PlayerX)
        cp 120
        ret nc
        jr CameraFollow
CameraCheckRight:
        ld a,(CameraMode)
        bit 1,a
        ret z
        ld hl,(CameraMax)
        ld de,(CameraWorld)
        or a
        sbc hl,de
        ret c
        ld a,h
        or a
        jr nz,CameraFollowRight
        ld a,l
        cp 96
        jr c,CameraForceRight
CameraFollowRight:
        ld a,(PlayerX)
        cp 120
        ret c
CameraFollow:
        ld a,(DriveXFrac)
        ld e,a
        ld a,(PlayerX)
        sub 120
        ld d,a
        jp m,CameraTowardsLeft
        cp 3
        jr c,CameraRight
CameraForceRight:
        ld de,0300h
CameraRight:
        ld hl,CameraMax
        jr CameraMove
CameraTunnel:
        ; $3698: lock the player's centre to the centre of the screen.
        ld a,(PlayerX)
        sub 120
        ld e,a
        sbc a,a
        ld d,a
        ld hl,(CameraWorld)
        add hl,de
        ld (CameraWorld),hl
        ld a,l
        ld (CameraX),a
        ld hl,DriveXFrac
        ld a,(CameraFraction)
        add a,(hl)
        jr nc,CameraTunnelFraction
        ld de,(CameraWorld)
        inc de
        ld (CameraWorld),de
        push af
        ld a,e
        ld (CameraX),a
        pop af
CameraTunnelFraction:
        ld (CameraFraction),a
        ld (hl),0
        ld a,120
        ld (PlayerX),a
        ret
CameraChooseExit:
        ; $3580 resolves these single-boundary junctions and pans at 3 px/tick.
        ld hl,(CameraWorld)
        ld de,(CameraMin)
        or a
        sbc hl,de
        jr c,CameraForceRight
        jr CameraForceLeft
CameraTowardsLeft:
        cp -3
        jr nc,CameraLeft
CameraForceLeft:
        ld de,-768
CameraLeft:
        ld hl,CameraMin
CameraMove:
        ld c,(hl)
        inc hl
        ld b,(hl)               ; integer world limit
        ld hl,(CameraFraction)  ; prior fraction and low integer byte
        ld a,(CameraWorld+1)
        bit 7,d
        jr nz,CameraMoveLeft
        add hl,de
        adc a,0
        cp b
        jr c,CameraStore
        jr nz,CameraAtLimit
        ld a,h
        cp c
        ld a,b
        jr c,CameraStore
        jr CameraAtLimit
CameraMoveLeft:
        add hl,de               ; signed high byte: -1 plus carry
        adc a,255
        bit 7,a
        jr nz,CameraAtLimit
        cp b
        jr c,CameraAtLimit
        jr nz,CameraStore
        ld a,h
        cp c
        ld a,b
        jr nc,CameraStore
CameraAtLimit:
        ld a,(CameraMode)
        bit 2,a
        jr nz,CameraBounded
        xor a                  ; one-way pans end here until the next distance event
        ld (CameraMode),a
CameraBounded:
        ld h,c
        ld l,0
        ld a,b
CameraStore:
        ld (CameraWorld+1),a
        ld de,(CameraFraction)
        ld (CameraFraction),hl
        ld a,h
        ld (CameraX),a
        ; Keep the player's world coordinate stable as the window pans.
        ex de,hl
        or a
        sbc hl,de
        ld a,(DriveXFrac)
        ld e,a
        ld a,(PlayerX)
        ld d,a
        add hl,de
        ld a,h
        cp 24
        jr nc,CameraRightEdge
        ld hl,01800h
CameraRightEdge:
        cp 216
        jr c,CameraPlayer
        ld hl,0d7ffh
CameraPlayer:
        ld a,h
        ld (PlayerX),a
        ld a,l
        ld (DriveXFrac),a
        ret

; Camera events at $36C4.
CameraWindows1:
        dw 05700h
        db 01h
        dw 0,256
        dw 05e00h
        db 02h
        dw 0,256
        dw 0ffffh

; Camera events at $36F4.
CameraWindows2:
        dw 01580h
        db 04h
        dw 0,256
        dw 02510h
        db 04h
        dw 0,512
        dw 03e00h
        db 03h
        dw 256,256
        dw 0ffffh

; Camera events at $3894.
CameraWindows3:
        dw 00000h
        db 08h
        dw 0,65535
        dw 0ffffh

; Camera events at $3734.
CameraWindows4:
        dw 01100h
        db 01h
        dw 0,256
        dw 01c00h
        db 02h
        dw 0,256
        dw 02700h
        db 02h
        dw 256,512
        dw 03200h
        db 01h
        dw 256,512
        dw 03e00h
        db 01h
        dw 0,256
        dw 04b00h
        db 02h
        dw 0,128
        dw 04c00h
        db 02h
        dw 128,256
        dw 04e00h
        db 02h
        dw 256,288
        dw 04f20h
        db 02h
        dw 288,320
        dw 04f60h
        db 02h
        dw 320,352
        dw 04fc0h
        db 02h
        dw 352,384
        dw 05000h
        db 02h
        dw 384,416
        dw 05040h
        db 02h
        dw 416,448
        dw 050a0h
        db 02h
        dw 448,512
        dw 050c0h
        db 02h
        dw 480,512
        dw 050e0h
        db 02h
        dw 512,512
        dw 05200h
        db 01h
        dw 256,512
        dw 05600h
        db 01h
        dw 0,256
        dw 05b00h
        db 02h
        dw 0,128
        dw 05c00h
        db 02h
        dw 128,256
        dw 08000h
        db 04h
        dw 0,512
        dw 0ffffh

; Camera events at $38B4.
CameraWindows5:
        dw 01500h
        db 04h
        dw 0,512
        dw 05e00h
        db 03h
        dw 256,256
        dw 06180h
        db 013h
        dw 256,256
        dw 07000h
        db 04h
        dw 0,512
        dw 08100h
        db 03h
        dw 256,256
        dw 08480h
        db 013h
        dw 256,256
        dw 08b00h
        db 03h
        dw 256,256
        dw 0ffffh
