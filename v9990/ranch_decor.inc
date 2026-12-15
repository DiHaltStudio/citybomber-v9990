; The descriptors are sorted by world Y. A hit or nearby traffic can
; promote a background hedge into the ordinary tree actor pool.
RanchDecorCleared equ 0e980h
RanchFirstDecor equ 0ea30h
RanchCurrentDecor equ RanchFirstDecor+2
RanchDecorIndex equ RanchCurrentDecor+2
RanchDecorRow equ RanchDecorIndex+1
RanchDecorMin equ RanchDecorRow+1
RanchDecorPast equ RanchDecorMin+1
RanchDecorArmed equ RanchDecorPast+1
HedgePositions equ RanchDecorArmed+1
HedgeRestore equ HedgePositions+2
HedgeRestoreBank equ HedgeRestore+2
HedgeTraffic equ HedgeRestoreBank+1
HedgeFreeSlot equ HedgeTraffic+1

RanchDecorReset:
        ld hl,0
        ld (HedgePositions),hl
        ld a,(Stage)
        cp 1
        jr z,HedgeLoadField
        cp 4
        ret nz
        ld bc,HedgeCount5
        ld hl,HedgePositions5
        ld de,HedgeRestore5Ptr
        ld a,HedgeRestore5Bank
        jr HedgeLoad
HedgeLoadField:
        ld bc,HedgeCount2
        ld hl,HedgePositions2
        ld de,HedgeRestore2Ptr
        ld a,HedgeRestore2Bank
HedgeLoad:
        or a
        ret z
        ld (HedgeRestoreBank),a
        ld (HedgeRestore),de
        ld (HedgePositions),hl
        ld (RanchFirstDecor),hl
        xor a
        ld hl,RanchDecorCleared
        ld (hl),a
        ld de,RanchDecorCleared+1
        dec bc
        ld a,b
        or c
        ret z
        ldir
        ret

RanchMaybeDecor:
        ld hl,(HedgePositions)
        ld a,h
        or a
        ret z
        ld a,(ShotTTL)
        or a
        jr nz,RanchDecorWeapons
        ld a,(BazState)
        cp 4
        jr nc,RanchDecorWeapons
        ld a,(PickGear)
        and 4
        jr nz,RanchDecorWeapons
        ld (RanchDecorArmed),a
        ld hl,TreeCandidates
        cp (hl)
        jr nz,HedgeWideRange
        ld de,92*256+63           ; the player's 148..176 screen-Y band
        ld a,(Cooldown)
        ld hl,PlayerBlast
        or (hl)
        ld hl,DriveJumpPhase
        or (hl)
        jr z,RanchDecorRange
        ld d,0                    ; no contact while the player is protected
        jr RanchDecorRange
RanchDecorWeapons:
        ld a,1
        ld (RanchDecorArmed),a
HedgeWideRange:
        ld de,255*256+1          ; weapons may hit elsewhere in the viewport
RanchDecorRange:
        ld (RanchDecorMin),de
        ld hl,(RanchFirstDecor)
RanchScanDecor:
        ld c,(hl)
        inc hl
        ld b,(hl)
        inc hl                    ; next two bytes are the world X
        ld de,(Distance)
        ld a,c
        sub e
        ld e,a
        ld a,b
        sbc a,d
        jp c,RanchRetireDecor
        or a
        ret nz
        ld a,(RanchDecorPast)
        cp e
        ret c
        ret z
        ld a,(RanchDecorMin)
        dec a
        cp e
        jp nc,RanchAdvanceDecor
        ld a,207+GameShift
        sub e
        ld (TreeY),a
        sbc a,a
        ld (TreeY+1),a
        dec hl
        dec hl
        ld (RanchCurrentDecor),hl
        inc hl
        inc hl
        ld e,(hl)
        inc hl
        ld d,(hl)
        ex de,hl
        ld de,(CameraWorld)
        or a
        sbc hl,de
        ld a,h
        or a
        jp nz,RanchNextDecor
        ld (TreeX),hl
        ld de,TreeCandidates
        ld a,(de)
        or a
        jr nz,RanchLoadedRows
        ld a,(RanchDecorArmed)
        or a
        jr nz,RanchLoadedRows
        ld a,(PlayerX)
        add a,21
        sub l
        cp 27
        jp nc,RanchNextDecor

        ; Only remove rows already in the VRAM ring. The basic projectile
        ; and both shield emitters are well inside this window.
RanchLoadedRows:
        ld hl,(RanchCurrentDecor)
        ld e,(hl)
        inc hl
        ld h,(hl)
        ld l,e
        srl h
        rr l
        srl h
        rr l
        srl h
        rr l
        dec hl
        dec hl
        ld a,l
        ld (RanchDecorRow),a
        ld de,6
        add hl,de
        ld de,(RowsLoaded)
        or a
        sbc hl,de
        jp c,RanchNextDecor
        ld a,h
        or a
        jp nz,RanchNextDecor
        ld a,l
        cp 29
        jp nc,RanchNextDecor

        ld hl,(RanchCurrentDecor)
        ld de,(HedgePositions)
        or a
        sbc hl,de
        srl h
        rr l
        srl h
        rr l
        ld a,l
        ld (RanchDecorIndex),a
        add a,RanchDecorCleared&255
        ld l,a
        ld a,0
        adc a,RanchDecorCleared/256
        ld h,a
        ld a,(hl)
        or a
        jp nz,RanchNextDecor
        ld (HedgeTraffic),a

        ; Reserve a slot before testing an attack which can consume a shot.
        push iy
        call HedgeFindSlot
        ld (HedgeFreeSlot),iy
        pop iy
        jp nz,RanchNextDecor
        ld a,(RanchDecorArmed)
        or a
        jr z,RanchCheckBody
        ld a,(TreeX)
        sub 8
        ld e,a
        ld a,(TreeY)
        sub 16
        ld d,a
        call ShotHitCar
        jp c,RanchDecorHit
RanchCheckBody:
        ld a,(PlayerBlast)
        or a
        jr nz,HedgeCheckTraffic
        ld a,(Cooldown)
        or a
        jr nz,HedgeCheckTraffic
        ld a,(DriveJumpPhase)
        or a
        jr nz,HedgeCheckTraffic
        ld a,(TreeY)
        sub PlayerY-14
        cp 29
        jr nc,HedgeCheckTraffic
        ld a,(PlayerX)
        add a,21
        ld hl,TreeX
        sub (hl)
        cp 27
        jr nc,HedgeCheckTraffic
        ld a,(PickGear)
        bit 2,a
        jr nz,RanchDecorHit
        push ix
        call TreeCrash
        pop ix
        jr RanchDecorHit

HedgeCheckTraffic:
        ; A rival within the mask bounds needs the existing exact test.
        ; Compare low bytes here. Wraparound can only add candidates.
        ld hl,(RanchCurrentDecor)
        ld b,(hl)
        inc hl
        inc hl
        ld c,(hl)
        ld de,TreeCandidates
        ld h,EnemyActors/256
HedgeTrafficLoop:
        ld a,(de)
        inc de
        or a
        jr z,RanchNextDecor
        ld l,a
        ld a,b
        sub (hl)
        add a,16
        cp 32
        jr nc,HedgeTrafficLoop
        dec l
        dec l
        dec l
        push de
        ld a,c
        sub (hl)
        ld d,a
        dec l
        dec l
        ld l,(hl)                  ; rival ID
        ld h,ImpactDx/256
        ld a,d
        sub (hl)                   ; include the side-impact offset
        add a,16
        cp 32
        pop de
        ld h,EnemyActors/256
        jr nc,HedgeTrafficLoop
        ld a,1
        ld (HedgeTraffic),a
        jr RanchDecorHit

RanchRetireDecor:
        inc hl
        inc hl
        ld (RanchFirstDecor),hl
        jp RanchScanDecor
RanchAdvanceDecor:
        inc hl
        inc hl
        jp RanchScanDecor
RanchNextDecor:
        ld hl,(RanchCurrentDecor)
        ld de,4
        add hl,de
        jp RanchScanDecor

RanchDecorHit:
        ld a,(RanchDecorIndex)
        ld e,a
        ld d,0
        ld hl,RanchDecorCleared
        add hl,de
        ld (hl),1
        ex de,hl
        add hl,hl
        add hl,hl
        add hl,hl
        add hl,hl
        add hl,hl
        ld de,(HedgeRestore)
        add hl,de
        push hl
        ld hl,(RanchCurrentDecor)
        inc hl
        inc hl
        ld e,(hl)
        inc hl
        ld a,(hl)
        ld b,0
        cp 1
        jr nz,RanchDecorColumn
        inc b                    ; middle strip belongs to both pages
RanchDecorColumn:
        rrca
        rrca
        and 0c0h
        ld c,a
        ld a,e
        sub 16
        rrca
        rrca
        and 63
        or c
        ld c,a
        ld a,(RanchDecorRow)
        ld e,a
        pop hl
        call RanchEraseDecor

        ld iy,(HedgeFreeSlot)
        ld hl,TreeCount
        inc (hl)
        ld hl,(RanchCurrentDecor)
        ld a,(hl)
        inc hl
        ld (iy+1),a
        ld a,(hl)
        inc hl
        ld (iy+2),a
        ld a,(hl)
        inc hl
        ld (iy+3),a
        ld a,(hl)
        ld (iy+4),a
        ld (iy+5),0
        ld (iy+0),1
        ld (iy+7),0
        call TreeSelectPalette
        ld a,(HedgeTraffic)
        or a
        jp nz,TreeCheckTraffic
        call TreeLaunch
        jp TreeDraw

HedgeFindSlot:
        ld iy,TreeSlots
        ld bc,10
        ld a,20
HedgeSlotLoop:
        bit 0,(iy+0)
        ret z
        add iy,bc
        dec a
        jr nz,HedgeSlotLoop
        or 1
        ret

HedgePositions2: incbin "hedge2-positions.bin"
        dw 0ffffh
HedgePositions5: incbin "hedge5-positions.bin"
        dw 0ffffh
