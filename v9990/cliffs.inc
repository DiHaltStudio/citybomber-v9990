; Executed from playfield RAM while the mixed-pixel bank is selected.
; Only type 5 confines the driver, including during a jump or the respawn
; blink. Type 8 must still reach the normal ground collision handler.
CliffDriver:
        ld hl,(Distance)
        ld de,207+GameShift-PlayerY
        add hl,de
        ld a,h
        cp 063h
        ret nc
        ld a,(PlayerX)
        ld e,a
        ld a,8
        call ImpactWorldX       ; keep Y in HL
        ld e,255
        call CliffLimit
        ret nc
        ; Keep the corrected world position visible even when the bend
        ; outruns the normal 3px camera pan. Only Present writes scroll.
        ld de,(CameraWorld)
        push hl
        or a
        sbc hl,de
        ld a,h
        or a
        jr nz,CliffPan
        ld a,l
        cp 32
        jr c,CliffPanLeft
        cp 224
        jr nc,CliffPanRight
        pop hl
        jr CliffSave
CliffPan:
        bit 7,h
        jr nz,CliffPanLeft
CliffPanRight:
        ld a,223
        jr CliffPanTo
CliffPanLeft:
        ld a,32
CliffPanTo:
        pop hl
        ld e,a
        ld d,0
        or a
        sbc hl,de
        ld (CameraWorld),hl
        ld a,l
        ld (CameraX),a
        xor a
        ld (CameraFraction),a
        ld a,e
CliffSave:
        sub 8
        ld (PlayerX),a
        xor a
        ld (DriveXFrac),a
        ld (PlayerImpulse),a
        ld (PlayerRemainder),a
        ret

; BC = centre X, HL = world Y below $6300. E=$7F for a grounded driver
; following both edges, $FF for the player. Carry returns corrected HL.
CliffPursuit:
        call CliffLimit
        ld a,ActorLogicBank
        ld (BankReg),a
        ret

CliffLimit:
        ld a,Ground4Bank+1
        ld (BankReg),a
        srl h
        rr l
        srl h
        rr l
        res 0,l
        ld a,h
        add a,090h
        ld h,a
        ld a,b
        rrca
        rrca
        rrca
        ld d,a
        ld a,c
        rrca
        rrca
        rrca
        and 31
        or d
        ld d,a                  ; driver's tile column
        ld c,e                  ; preserve the actor mask for the correction
        ld a,(hl)
        and e
        jp m,CliffRight
        cp d
        jr c,CliffRight
        jr z,CliffRight
        ld e,0
        jr CliffInside
CliffRight:
        inc hl
        ld a,(hl)
        and e
        ret m                   ; AND cleared carry
        cp d
        jr z,CliffFromRight
        ret nc
CliffFromRight:
        ld e,-1
CliffInside:
        ld l,a
        bit 7,c
        jr nz,CliffShoulder
        ld d,e
        ; Place a redirected pursuer a chassis half-width inside the bend.
        ld a,e
        xor 8                   ; left +8, right -9
        ld e,a
CliffColumn:
        ld h,0
        add hl,hl
        add hl,hl
        add hl,hl
        add hl,de
        scf
        ret
CliffFree:
        or a
        ret

; Stage 4, material 5 only. L = road edge (exclusive on the right),
; D = chassis centre column, E = 0 left or -1 right. Reuse this side for
; the slide so a car on rock never needs a pixel-by-pixel lane search.
CliffShoulderTiles equ 3
CliffShoulder:
        ld a,e
        or a
        jr nz,CliffShoulderRight
        inc a
        ld (SlideDirection),a
        ld a,l
        sub CliffShoulderTiles
        jr c,CliffFree          ; the world edge is closer than the allowance
        cp d
        jr c,CliffFree
        ret z
        jr CliffShoulderLimit
CliffShoulderRight:
        ld (SlideDirection),a
        ld a,l
        add a,CliffShoulderTiles
        cp d
        jr z,CliffShoulderLimit
        ret nc
CliffShoulderLimit:
        ld d,e                  ; signed pixel offset 0 or -1
        ld l,a
        jr CliffColumn
