; Highway scenery and traffic share a world-space profile. The 68000 reads
; the top three collision bits under each car. Across these nine sections
; all 32 tile columns have the same depth in each eight-pixel row.
FreewayWheels  equ 0d600h        ; two bytes per ID, $D6F0/$D6F2 for patrols
FreewayCarZoom equ 0d700h        ; indexed by stable stage-local traffic ID
FreewayRoadZoom:
        ld a,h
        cp 52
        ld a,128
        jr nc,FreewayFlat       ; beyond the last gate (or before world zero)
        ld a,l
        add a,a
        ld a,h
        rla
        ld e,a                  ; unsigned Y / 128
        ld d,0
        ld a,l
        rrca
        rrca
        rrca
        and 15                  ; row within that page
        ld hl,FreewayPages
        add hl,de
        add a,(hl)
        cp 16                   ; first page of levels is reserved for ordinary tarmac
        jr c,FreewayFlat
        ld e,a
        ld hl,FreewayLevels
        add hl,de
        ld a,(hl)
        scf                     ; material 12, including both level approaches
        ret
FreewayFlat:
        ld a,128
        or a
        ret

; Move the current divisor in C towards target A ($161E0/$85B4).
FreewayZoomStep:
        cp c
        ret z
        ld a,c
        jr c,FreewayGrow
        add a,8
        ret
FreewayGrow:
        sub 8
        ret

; $D6F8 centres the shrinking sprite before the next tyre probe. Return
; the native integer correction (0..7 pixels) for current divisor C.
FreewayCarCorrection:
        ld a,c
        sub 128
        rrca
        rrca
        rrca
        ld e,a
        ld d,0
        ld hl,FreewayCentreCorrection
        add hl,de
        ld a,(hl)
        ret

; $161E0 updates the display centre before $143E6 advances the actor.
; The following tick probes from that saved centre (+8 for a straight tyre).
; HL = previous tyre Y, DE = base Y, B = Q8 fraction, C = current divisor.
FreewayWheelStep:
        push hl
        push de
        push bc
        ld a,(hl)
        inc hl
        ld h,(hl)
        ld l,a
        ld a,h
        or l
        jr nz,FreewayProbeWheel
        ex de,hl
        ld de,8
        add hl,de
FreewayProbeWheel:
        call FreewayRoadZoom
        pop bc
        pop de
        pop hl
        jr c,FreewaySlope
        xor a
        ld (hl),a
        inc hl
        ld (hl),a
        ld a,128
        ret
FreewaySlope:
        push hl
        push de
        call FreewayZoomStep
        ld c,a
        sub 128
        rrca
        rrca
        ld e,a                  ; two-byte Q8 correction per 8 divisor units
        ld d,0
        ld hl,FreewayCentreQ8
        add hl,de
        ld a,b                  ; original Y fraction also enters the rounding
        add a,(hl)
        inc hl
        ld a,8
        adc a,(hl)
        ld l,a
        ld h,0
        pop de
        add hl,de
        ex de,hl
        pop hl
        ld (hl),e
        inc hl
        ld (hl),d
        ld a,c
        ret

FreewayTrafficTick:
        ld h,FreewayCarZoom/256
        ld l,(ix+0)
        ld c,(hl)
        ld a,l
        add a,a
        ld l,a
        ld h,FreewayWheels/256
        ld e,(ix+5)
        ld d,(ix+6)
        ld b,(ix+4)
        call FreewayWheelStep
        ld h,FreewayCarZoom/256
        ld l,(ix+0)
        ld (hl),a
        ret

; Write a pre-scaled P1 silhouette anchored on the original 32x32 centre.
; B still counts the remaining road actors, HL points to the next CarList
; record, IX to the free SAT slot. Do not disturb the collision coordinates.
FreewayTrafficDraw:
        push bc
        push hl
        push de
        ld a,(CarPose)
        and 038h
        rrca
        rrca
        ld e,a
        ld d,0
        ld hl,FreewayLiveries
        add hl,de
        ld b,(hl)               ; palette
        inc hl
        ld c,(hl)               ; pose table base for this sheet group
        ld h,FreewayCarZoom/256
        ld a,(CarID)
        ld l,a
        ld a,(hl)
        cp 144
        jr c,FreewayTrafficPose
        inc c
        cp 160
        jr c,FreewayTrafficPose
        inc c
        cp 192
        jr c,FreewayTrafficPose
        inc c
        cp 224
        jr c,FreewayTrafficPose
        inc c
FreewayTrafficPose:
        ld a,c
        add a,a
        add a,c
        ld c,a
        ld a,(CarPose)
        and 7
        jr z,FreewayTrafficIndex
        cp 4
        ld a,1
        jr c,FreewayTrafficIndex
        inc a
FreewayTrafficIndex:
        add a,c
        add a,a
        ld e,a
        ld d,0
        ld hl,FreewayCarPoses
        add hl,de
        ld e,(hl)
        inc hl
        ld d,(hl)
        ex de,hl
        pop de
        ld a,e
        add a,8
        ld e,a                  ; centre X
        ld a,d
        sub 172
        cp 44
        sbc a,a
        and 020h
        or b
        ld b,a
        ld a,d
        add a,15                ; centre Y less one for the V9990 SAT
        ld d,a
FreewayTrafficPoseReady:
        ld c,(hl)
        inc hl
FreewayTrafficPart:
        ld a,(hl)
        inc hl
        add a,d
        ld (ix+0),a
        ld a,(hl)
        inc hl
        ld (ix+1),a
        ld a,(hl)
        inc hl
        ; All strips start within +/-16 of the centre. Negative X has
        ; V9990 high bits 3; positive overflow past 255 uses high bit 1.
        or a
        jp p,FreewayTrafficRight
        add a,e
        ld (ix+2),a
        sbc a,a
        cpl
        and 3
        jr FreewayTrafficFlags
FreewayTrafficRight:
        add a,e
        ld (ix+2),a
        ld a,0
        adc a,0
FreewayTrafficFlags:
        or b
        ld (ix+3),a
        inc ix
        inc ix
        inc ix
        inc ix
        dec c
        jr nz,FreewayTrafficPart
        pop hl
        pop bc
        ret
FreewayLiveries: db 040h,0,080h,5,0c0h,5,080h,10,0c0h,10

; The rotor swaps four complete sprite sheets each turn. Install identical
; highway-only car tiles into all four at stage load, once with display off.
; The default R25=12 sheet persists between stages and must be restored.
FreewayLoad:
        ld a,(Stage)
        cp 2
        jr z,FreewayInstall
        ld a,(FreewayInstalled)
        or a
        ret z
        xor a
        ld (FreewayInstalled),a
        ld a,3
        ld hl,04000h
        call SetAddress
        ld hl,BlueTurnsChunks
        call UploadChunks
        ld a,3
        ld hl,05800h
        call SetAddress
        ld hl,RivalPatternsChunks
        jp UploadChunks
FreewayInstall:
        call FreewayPlayerLoad
        ld a,1
        ld (FreewayInstalled),a
        xor a
        ld hl,FreewayWheels
        ld (hl),a
        ld de,FreewayWheels+1
        ld bc,255
        ldir
        ld hl,FreewayCarZoom
        ld (hl),128
        ld de,FreewayCarZoom+1
        ld bc,255
        ldir
        ld de,0180h             ; bank, high byte of sprite table base $18000
FreewayInstallSheet:
        push de
        ld hl,01800h
        ld a,e
        add a,h
        ld h,a
        ld a,d
        call SetAddress
        ld hl,Freeway48Chunks
        call UploadChunks
        pop de
        push de
        ld hl,02800h
        ld a,e
        add a,h
        ld h,a
        ld a,d
        call SetAddress
        ld hl,Freeway80Chunks
        call UploadChunks
        pop de
        push de
        ld hl,04000h
        ld a,e
        add a,h
        ld h,a
        ld a,d
        call SetAddress
        ld hl,Freeway128Chunks
        call UploadChunks
        pop de
        push de
        ld hl,05800h
        ld a,e
        add a,h
        ld h,a
        ld a,d
        call SetAddress
        ld hl,FreewayPoliceChunks
        call UploadChunks
        pop de
        ld a,d
        cp 3
        ret z
        ld a,e
        add a,080h
        ld e,a
        jr nc,FreewayInstallSheet
        inc d
        jr FreewayInstallSheet
FreewayInstalled: db 0
        include "freeway_depth.inc"
        include "freeway_poses.inc"
