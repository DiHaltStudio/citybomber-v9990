; Runs from RAM. PlayerArt is mapped only for the pose tables and JumpDraw.
FreewayPlayerReset:
        ld a,128
        ld (FreewayPlayerDiv),a
        ld (FreewayTakeoff),a
        ld (FreewayLanding),a
        ret

FreewayPlayerPrepare:
        ld a,(Stage)
        cp 2
        ret nz
        ld hl,(Distance)
        ld de,80                 ; $825B0 = camera Y + 80, all 2137 readings
        add hl,de
        call FreewayRoadZoom
        ld (FreewayLanding),a     ; +$4A follows the ground throughout the jump
        ld b,a
        ld a,(DriveJumpPhase)
        or a
        ret nz
        ld a,(FreewayPlayerDiv)
        ld c,a
        ld a,(Pressed)
        and 1
        jr z,FreewayGroundStep
        ld hl,(DriveSpeed)
        ld a,h
        or l
        ld a,c
        jr nz,FreewayGroundSave ; $68DC takes the actual divisor at lift-off
FreewayGroundStep:
        ld a,b
        call FreewayZoomStep
FreewayGroundSave:
        ld (FreewayPlayerDiv),a
        ld (FreewayTakeoff),a
        ret

; Called just after DriveRise has set the height relative to the take-off point.
FreewayPlayerRise:
        ld a,(Stage)
        cp 2
        ret nz
        ld a,(DriveJumpHeight)
        ld b,a
        ld a,(FreewayTakeoff)
        sub b
        ld (FreewayPlayerDiv),a
        ret

FreewayPlayerFall:
        ; $6980 adds the high byte of falling velocity to the actual zoom.
        ; Falling onto a receding road may continue BELOW the take-off point.
        ld hl,(DriveJumpVel)
        ld de,16
        add hl,de
        ld (DriveJumpVel),hl
        ld a,(FreewayPlayerDiv)
        add a,h
        ld b,a
        ld a,(FreewayLanding)
        jr c,FreewayPlayerLand
        cp b
        jr c,FreewayPlayerLand
        sub b
        ld (DriveJumpHeight),a  ; actual separation from the landing surface
        ld a,b
        ld (FreewayPlayerDiv),a
        ld a,0
        jr z,FreewayPlayerAirFlag
        inc a
FreewayPlayerAirFlag:
        ld (DriveAirborne),a
        ret
FreewayPlayerLand:
        ld (FreewayPlayerDiv),a
        jp DriveLand

FreewayPlayerDraw:
        ld a,(FreewayPlayerDiv)
        cp 134
        jr nc,FreewayPlayerSmall
        ld b,a
        ld a,(DriveJumpPhase)
        cp 2
        jp c,DrawPlayerRegular
        cp 4
        jp nc,DrawPlayerRegular
        ld a,(FreewayTakeoff)
        cp 128
        jr nz,FreewayAirLookup
        ld a,(FreewayLanding)
        cp 128
        jp z,DrawPlayerRegular  ; the original jump sequence on level ground
FreewayAirLookup:
        ld a,PlayerArtBank
        ld (BankReg),a
        ld a,128
        sub b
        jr nc,FreewayAirHeight
        xor a
FreewayAirHeight:
        add a,a
        ld e,a
        ld a,(DriveJumpLimit)
        cp 72
        ld hl,JumpIndexHigh
        jr z,FreewayAirPose
        ld hl,JumpIndexNormal
FreewayAirPose:
        ld a,e
        jp JumpOffset

FreewayPlayerSmall:
        ld l,0
        cp 159
        jr c,FreewayChooseChassis
        ld l,64
        cp 191
        jr c,FreewayChooseChassis
        ld l,128
        cp 223
        jr c,FreewayChooseChassis
        ld l,192
FreewayChooseChassis:
        ld a,(DriveJumpLimit)
        cp 72
        jr nz,FreewayNose
        set 5,l
FreewayNose:
        ld a,(DriveJumpPhase)
        cp 1
        jr nz,FreewayDrivePose
        ld a,(DrivePhaseTicks)
        cp 4
        jr c,FreewaySetRaised
FreewayDrivePose:
        ld a,(DriveNoseUp)
        or a
        jr z,FreewayDirection
FreewaySetRaised:
        set 4,l
FreewayDirection:
        ld a,(DriveShowHeading)
        rrca
        rrca
        and 15
        or l
        ld l,a
        ld h,0
        add hl,hl
        ld de,FreewayPlayerPoseTable
        add hl,de
        ld a,PlayerArtBank
        ld (BankReg),a
        xor a
        jp JumpOffset            ; same 3-byte parts and page tags as a high jump

FreewayPlayerMount:
        ld a,PlayerArtBank
        ld (BankReg),a
        ld a,(FreewayPlayerDiv)
        cp 134
        jp c,DrawPlayerMount
        ld b,0
        cp 159
        jr c,FreewayGunAngle
        ld b,9
        cp 191
        jr c,FreewayGunAngle
        ld b,18
        cp 223
        jr c,FreewayGunAngle
        ld b,27
FreewayGunAngle:
        ld a,(DriveSpin)
        or a
        ret nz
        ld a,(FireEdge)
        or a
        jr z,FreewayGunPart
        ld a,(Keys)
        and 090h
        cp 010h
        jr z,FreewayGunLeft
        cp 080h
        jr nz,FreewayGunPart
        inc b
        inc b
        inc b
FreewayGunLeft:
        inc b
        inc b
        inc b
FreewayGunPart:
        ld l,b
        ld h,0
        ld de,FreewayGunParts
        add hl,de
        ld a,(hl)
        ld (ix+1),a
        inc hl
        ld a,(PlayerX)
        add a,8
        add a,(hl)              ; negative offset from centre
        ld (ix+2),a
        ld a,043h
        adc a,0
        and 043h
        ld (ix+3),a
        inc hl
        ld a,(DriveNoseUp)
        or a
        ld a,PlayerY
        jr z,FreewayGunY
        add a,8                 ; raised mount follows the smaller body
FreewayGunY:
        add a,(hl)
        ld (ix+0),a
        ld de,4
        add ix,de
        ret

; A=tag (128..157), B=destination Y high byte, selected rotor sheet.
FreewayPlayerPresent:
        sub 128
        ld l,a
        ld h,0
        ld e,a
        ld d,h
        add hl,hl
        add hl,de
        ld de,FreewayPlayerBlits
        add hl,de
        ld a,(hl)
        inc hl
        ld d,(hl)
        inc hl
        ld c,(hl)               ; SX high byte selects the P1 bank
        ld h,a
        ld e,020h               ; same chassis window as JumpPresent
        jp SpriteRowWait

; The screen is off. Decompress one independent 2 KiB sheet in temporary
; $E800 RAM, then upload it. No decompression takes place while driving.
FreewayPlayerLoad:
        ; The same 3 cropped patterns occupy 29..31 on all four rotor sheets.
        ld a,FreewayPlayerGunBank
        ld (BankReg),a
        ld a,1
        ld hl,08868h            ; $18868 on sheet 0, last 3 slots of second row
        ld d,1
FreewayGunSheet:
        push af
        push de
        push hl
        ld de,FreewayPlayerGunPtr
        ld b,16
FreewayGunLine:
        push bc
        push af
        push de
        call SetAddress
        pop de
        ex de,hl
        ld bc,01860h
        otir
        ex de,hl
        ld bc,128
        add hl,bc
        pop af
        pop bc
        djnz FreewayGunLine
        pop hl
        pop de
        pop af
        inc d
        bit 7,h
        jr z,FreewayGunSameBank
        inc a
FreewayGunSameBank:
        ld b,a
        ld a,h
        xor 080h
        ld h,a
        ld a,b
        ld b,d
        dec b
        ld c,a
        ld a,b
        cp 4
        ld a,c
        jr nz,FreewayGunSheet
        ld ix,FreewayPlayerLoads
FreewayLoadPlayerPage:
        ld a,(ix+0)
        or a
        ret z
        ld (FreewayReadBank),a
        ld (BankReg),a
        ld l,(ix+2)
        ld h,(ix+3)
        ld de,0e800h
FreewayReadToken:
        call FreewayPackedByte
        or a
        jr z,FreewayUploadPage
        bit 7,a
        jr nz,FreewayReadMatch
        ld b,a
FreewayReadLiteral:
        call FreewayPackedByte
        ld (de),a
        inc de
        djnz FreewayReadLiteral
        jr FreewayReadToken
FreewayReadMatch:
        ld c,a
        call FreewayPackedByte
        push hl
        ld l,a
        ld a,c
        and 7
        ld h,a
        inc hl
        push de
        ex de,hl
        or a
        sbc hl,de
        pop de
        ld a,c
        rrca
        rrca
        rrca
        and 15
        add a,3
        ld c,a
        ld b,0
        ldir
        pop hl
        jr FreewayReadToken
FreewayUploadPage:
        ld a,(ix+1)
        ld l,(ix+4)
        ld h,(ix+5)
        call SetAddress
        ld hl,0e800h
        ld e,8
        ld c,Vram
FreewayUpload256:
        ld b,0
        otir
        dec e
        jr nz,FreewayUpload256
        ld de,6
        add ix,de
        jr FreewayLoadPlayerPage

FreewayPackedByte:
        ld a,(hl)
        inc hl
        bit 6,h
        ret z
        ld h,080h
        push af
        ld a,(FreewayReadBank)
        inc a
        ld (FreewayReadBank),a
        ld (BankReg),a
        pop af
        ret

FreewayPlayerDiv: db 128        ; player's actual native +2
FreewayTakeoff:   db 128        ; original +2 at the beginning of the jump
FreewayLanding:   db 128        ; original +$4A in flight
FreewayReadBank:  db 0
        include "freeway_player_load.inc"
