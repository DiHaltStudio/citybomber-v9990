; $1B542 uses unsigned world distance / 214 for the little red car on the
; START–GATE ruler. All its original sprites share plane B to avoid SAT load.
GaugeOn      equ 0d192h
GaugeStep    equ 0d193h
GaugeNext    equ 0d194h
GaugeOldRow  equ 0d196h
GaugeBank    equ 0d197h

ProgressPublish:
        ld a,(Phase)
        dec a
        jp nz,ProgressStop
        ld a,(GateCoast)
        or a
        jp nz,ProgressStop
        ld a,(PickShieldNumber)
        call ProgressShield
        ld a,(GaugeOn)
        or a
        jr z,ProgressStart
        ld hl,(Distance)
        ld de,(GaugeNext)
        or a
        sbc hl,de
        ret c
        ld a,(GaugeBank)
        ld (BankReg),a
        ld c,3
        ld a,(GaugeOldRow)
        call ProgressBase
        ld hl,(GaugeNext)
        ld a,(GaugeStep)
        ld bc,214
ProgressAdvance:
        inc a
        add hl,bc
        ex de,hl
        ld hl,(Distance)
        or a
        sbc hl,de
        ex de,hl
        jr nc,ProgressAdvance
        ld (GaugeNext),hl
        jr ProgressMarker
ProgressStart:
        ld a,1
        ld (GaugeOn),a
        ld hl,214
        ld (GaugeNext),hl
        ld a,12                    ; A palette 0, B palette 3 with the red inks
        call SelectPal
        ld a,(Stage)
        ld e,a
        ld d,0
        ld hl,GaugeBanks
        add hl,de
        ld a,(hl)
        ld (GaugeBank),a
        ld (BankReg),a
        xor a
        ld c,25
        call ProgressBase
        xor a
ProgressMarker:
        ld (GaugeStep),a
        ld h,0
        ld l,a
        repeat 5
        add hl,hl
        endrepeat
        ld de,08200h               ; 32-byte record for each pixel of progress
        add hl,de
        ld a,(hl)
        ld (GaugeOldRow),a
        inc hl
        ld c,3
        jr ProgressRows
ProgressStop:
        ld a,(GaugeOn)
        or a
        ret z
        xor a
        ld (GaugeOn),a
        call ProgressShield
        ld hl,08000h+150           ; transparent map in course-bank padding
        ld a,(GaugeBank)
        ld (BankReg),a
        xor a
        ld c,25
        call ProgressRows
        ld a,8
        jp SelectPal
ProgressShield:
        ld hl,PickShieldShown
        cp (hl)
        ret z
        ld (hl),a
        ld c,a
        call PanelSelect
        jp 0800fh                  ; two rows at x=112, y=16 in the panel bank
ProgressBase:
        ld h,0
        ld l,a
        add hl,hl
        ld d,h
        ld e,l
        add hl,hl
        add hl,de                  ; six pattern-name bytes per row
        set 7,h
ProgressRows:
        ex de,hl                   ; DE=source, A=first row, C=row count
        ld h,a
        ld l,2                     ; x=8 px on plane B
        srl h
        rr l
        inc l
        set 5,h
        set 6,h
        set 7,h
ProgressRow:
        push bc
        push hl
        push de
        ld a,7
        call SetAddress
        pop de
        ex de,hl
        ld bc,00660h
        otir
        ex de,hl
        pop hl
        ld bc,128
        add hl,bc
        pop bc
        dec c
        jr nz,ProgressRow
        ret
GaugeBanks: db Progress1Bank,Progress2Bank,Progress3Bank,Progress4Bank,Progress5Bank
