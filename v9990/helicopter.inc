; City and freeway use four complete P1 sprite sheets. They have
; identical car/weapon patterns and different art in slots 240–255.
HelicopterLoad:
        xor a
        ld (HeliFallRequested),a
        ld (HeliFallPage),a
        ld (HeliFlamePhase),a
        ld a,25
        out (RegSelect),a
        ld a,12
        out (RegData),a
        ld (HeliSheetNext),a
        ld a,(Stage)
        cp 5
        ret nc
        rrca
        ret c
        xor a
        ld hl,HeliActive
        ld (hl),a
        ld de,HeliActive+1
        ld bc,HeliEnd-HeliActive-1
        ldir
        xor a
        ld hl,08000h
        call SetAddress
        ld hl,HeliFallLowChunks
        call UploadChunks
        ld a,3
        ld hl,08000h
        call SetAddress
        ld hl,HeliFallHighChunks
        call UploadChunks
        ld a,12
        ld (HeliSheetNext),a
        ld a,(Stage)
        cp 4
        jr nz,HeliFullSheets
        ld a,12
        ld (HeliRanchWanted),a
        ld a,5
        ld hl,03800h
        call SetAddress
        ld hl,RanchRotorChunks
        jp UploadChunks
HeliFullSheets:
        ld a,1
        ld hl,08000h
        call SetAddress
        ld hl,HeliSheetsChunks
        call UploadChunks
        ld a,3
        ld hl,07800h
        call SetAddress
        ld hl,HeliLastChunks
        jp UploadChunks
HelicopterPresent:
        ld a,(HeliFallRequested)
        or a
        jr nz,HeliPublishBurn
        ld a,(HeliActive)
        cp 2
        jr z,HeliPresentFlight
        xor a
        ld (HeliFlamePhase),a
HeliPresentFlight:
        ld a,(Stage)
        cp 4
        jr nz,HeliSelectSheet
        ld a,(HeliRanchPage)
        ld c,a
        ld a,(HeliRanchWanted)
        cp c
        ret z
        ld (HeliRanchPage),a
        ld hl,HeliFallPage
        ld (hl),0               ; the ranch rotor now owns the row again
        sub 6
        rlca
        rlca
        rlca
        add a,070h              ; $53800..557ff physical, four 2 KiB rows
        ld d,a
        ld e,040h               ; $32000, patterns 64..79 in the R25=12 sheet
        ld b,6
        ld h,2                  ; source in the $50000 VRAM region
        jp SpriteRowCopy
HeliPublishBurn:
        ld c,a
        xor a
        ld (HeliFallRequested),a
        ld a,25
        out (RegSelect),a
        ld a,12
        out (RegData),a
        ld a,(HeliFallPage)
        cp c
        ret z
        ld a,c
        ld (HeliFallPage),a
        ld hl,HeliRanchPage
        ld (hl),0               ; restore regular ranch art on its next request
        dec a
        ld h,1                  ; physical $08000, SY = $100
        cp 16
        jr c,HeliBurnSource
        ld h,7                  ; physical $38000, SY = $700
HeliBurnSource:
        rlca
        rlca
        rlca
        rlca
        and 0f0h
        ld d,a
        ld e,040h               ; destination $32000, patterns 64..79
        ld b,6
        jp SpriteRowCopyLow
HeliSelectSheet:
        and 0fdh
        ret nz
        ld a,25
        out (RegSelect),a
        ld a,(HeliSheetNext)
        out (RegData),a
        ret
HeliSatFirst equ 0cf3ch
HeliSatPast  equ HeliSatFirst+2
HeliSatBytes equ HeliSatPast+2

HelicopterStep:
        xor a
        ld (HeliSatBytes),a
        ld a,(Stage)
        cp 5
        ret nc
        rrca
        ret c
        ld a,ActorLogicBank
        ld (BankReg),a
        jp HeliTick
; A fixed-bank return restores the actor code window after an effect.
HeliRotorSound:
        call AudioHeliRotor
        jr HeliRestoreBank
HeliBombSound:
        call AudioHeliBomb
        jr HeliRestoreBank
HeliDamage:
        ld a,2                  ; $861C selects state 5, before its $6BB8 entry tick
        ld (DriveSpin),a
        ld a,(DriveMaxRate)      ; $6BB8 enters at the current speed limit
        ld h,a
        ld l,0
        ld (DriveSpeed),hl
        call AudioCraterSpin
        jr HeliRestoreBank
HeliAward:
        call AudioHeliImpact
        call ScoreHelicopter
HeliRestoreBank:
        ld a,ActorLogicBank
        ld (BankReg),a
        ret
