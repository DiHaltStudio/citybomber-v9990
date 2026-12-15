; $82200 launcher, $82280 shell, $82300..$82480 fragments, $804e6 level.
; State 0 idle, 1 spawn, 2 rising, 3 falling, 4 landed, 5..7 blast frames.
BazLevel       equ 0c170h
BazState       equ 0c171h
BazZoom        equ 0c172h
BazApex        equ 0c173h
BazVelocity    equ 0c174h
BazTicks       equ 0c176h
BazScreenX     equ 0c177h       ; signed word, scroll-adjusted ground centre
BazScreenY     equ 0c179h
BazXFrac       equ 0c17bh
BazYFrac       equ 0c17ch
BazDistance    equ 0c17dh
BazCamera      equ 0c17fh
BazFragAge     equ 0c180h
BazFragOffset  equ 0c181h       ; +724 per tick in 8.8 units
BazFragMask    equ 0c183h       ; retained when an individual fragment hits
BazFragments   equ 0c184h       ; four [visible, pixel X, pixel Y] records

ShotEquipBazooka:
        ld hl,BazLevel
        ld a,(hl)
        cp 3
        ret nc
        inc (hl)
        ret

BazStep:
        ld e,a
        ld a,(BazState)
        or a
        ld a,e
        jr z,BazTrigger
        push af
        push bc
        call BazTick
        pop bc
        pop af
        or a
        ret z
        ld hl,BazState
        ld a,(hl)
        or a
        ret nz
        jr BazLaunch
BazTrigger:
        or a
        ret z
BazLaunch:
        ld a,(BazLevel)
        or a
        ret z
        call AudioBazooka
        ld a,1
        ld (BazState),a
        ld a,128
        ld hl,DriveJumpHeight
        sub (hl)
        ld (BazZoom),a
        sub 32
        ld (BazApex),a
        ld hl,0400h
        ld (BazVelocity),hl
        ld h,0
        ld l,c
        ld (BazScreenX),hl
        ld hl,PlayerY
        ld (BazScreenY),hl
        ld a,(DriveXFrac)
        ld (BazXFrac),a
        ld a,(DriveScrollFrac)
        cpl                     ; -floor(world Y) in screen-axis fixed point
        ld (BazYFrac),a
        ld a,(CameraX)
        ld (BazCamera),a
        ld hl,(Distance)
        ld (BazDistance),hl
        xor a
        ld (BazFragMask),a
        ret

BazTick:
        ld hl,BazCamera
        ld a,(CameraX)
        ld e,a
        ld a,(hl)
        ld (hl),e
        sub e
        ld e,a
        rlca
        sbc a,a
        ld d,a
        ld hl,(BazScreenX)
        add hl,de
        ld (BazScreenX),hl
        ld hl,(Distance)
        ld de,(BazDistance)
        ld (BazDistance),hl
        or a
        sbc hl,de               ; scroll this tick, including a stationary camera
        ld a,(BazState)
        cp 2
        jr c,BazFollowRoad
        cp 4
        jr nc,BazFollowRoad
        push hl                 ; landing tick freezes the projectile in world space
        call BazFlight
        pop hl
        ld a,(BazState)
        cp 4
        jr z,BazImpact
        call BazAddScroll
        ld de,(DriveSpeed)      ; $91d2 adds current speed, even on acceleration
        ld a,(BazYFrac)
        sub e
        ld (BazYFrac),a
        ld e,d
        ld d,0
        ld hl,(BazScreenY)
        sbc hl,de
        dec hl
        dec hl
        ld (BazScreenY),hl
        ret
BazImpact:
        call AudioExplosion
        call BazAddScroll
        ld hl,0
        ld (BazFragOffset),hl
        ld a,16
        ld (BazFragAge),a
        ld a,(BazLevel)
        cp 2
        ld a,3
        jr c,BazInstallFragments
        ld a,15
BazInstallFragments:
        ld (BazFragMask),a
        ld a,(BazLevel)
        cp 3
        jr nz,BazUpdateFragments
        ld a,64
        ld (BazZoom),a
        jr BazUpdateFragments
BazFollowRoad:
        call BazAddScroll
        ld hl,BazState
        ld a,(hl)
        cp 1
        jr nz,BazAnimate
        inc (hl)
        ret
BazAnimate:
        cp 4
        jr z,BazNextFrame
        ld hl,BazTicks
        dec (hl)
        jr nz,BazUpdateFragments
BazNextFrame:
        ld hl,BazState
        inc (hl)
        ld a,(hl)
        cp 8
        jr c,BazFrameTime
        xor a
        ld (hl),a
        ret
BazFrameTime:
        sub 5
        add a,a
        add a,9                 ; $91c4 timer release after 9, 11 and 13 ticks
        ld (BazTicks),a
BazUpdateFragments:
        ld a,(BazFragMask)
        or a
        ret z
        ld hl,BazFragAge
        ld a,(hl)
        or a
        jr z,BazClearFragments
        dec (hl)
        ld hl,(BazFragOffset)
        ld de,724
        add hl,de
        ld (BazFragOffset),hl
        jp BazProjectFragments
BazClearFragments:
        ld (BazFragMask),a
        ret
BazAddScroll:
        ld de,(BazScreenY)
        add hl,de
        ld (BazScreenY),hl
        ret

BazFlight:
        ; $8FBE and $8FEE test the main projectile before changing its
        ; height. A hit advances its own arc as well as the helicopter.
        call BazHeliContact
        jr nc,BazContinueFlight
        ld a,(HeliActive)
        cp 1
        jr nz,BazHeliAdvance     ; a falling target can stop a shell again
        ld (HeliHitPending),a
BazHeliAdvance:
        ld a,(BazState)
        cp 2
        jr z,BazStartFall
        jr BazLanded
BazContinueFlight:
        ld hl,(BazVelocity)
        ld a,(BazState)
        cp 3
        jr z,BazFall
        ld de,-16
        add hl,de
        ld (BazVelocity),hl
        ld a,(BazZoom)
        sub h
        ld (BazZoom),a
        ld hl,BazApex
        cp (hl)
        jr z,BazStartFall
        ret nc
BazStartFall:
        ld hl,0
        ld (BazVelocity),hl
        ld a,3
        ld (BazState),a
        ret
BazFall:
        ld de,16
        add hl,de
        ld (BazVelocity),hl
        ld a,(BazZoom)
        add a,h
        ld (BazZoom),a
        cp 129
        ret c
BazLanded:
        ld a,128
        ld (BazZoom),a
        ld a,4
        ld (BazState),a
        ret

BazHeliContact:
        ld a,(Stage)
        rra                         ; helicopter runs on stages 0, 2 and 4
        jr c,BazHeliMiss
        ld a,(HeliActive)
        or a
        jr z,BazHeliMiss
        cp 3
        jr z,BazHeliMiss         ; no primary sprite after it leaves the road
        ; $D70E adjusts the 16px shell origin independently of its Z.
        ld a,(BazZoom)
        or a
        jr z,BazHeliMiss
        call BazZoomQuotient
        ; HL = floor(32768 / divisor), as DIVU at $D702. A shell is
        ; 16px wide, so its ROM projection subtracts 8*(HL-256) in Q8.8.
        dec h
        add hl,hl
        add hl,hl
        add hl,hl
        ld b,h
        ld c,l
        ld a,(BazXFrac)
        sub c
        ld hl,(BazScreenX)
        ld a,l
        sbc a,b
        ld l,a
        jr nc,BazHeliColumn
        dec h
BazHeliColumn:
        ex de,hl
        ld a,(BazYFrac)
        add a,c
        ld hl,(BazScreenY)
        ld a,l
        adc a,b
        ld l,a
        jr nc,HeliInBox
        inc h
        jr HeliInBox
BazHeliMiss:
        or a
        ret
BazZoomQuotient:
        ld c,a
        ld hl,08000h
        xor a
        ld b,16
BazDivideZoom:
        add hl,hl
        rla
        jr c,BazSubtractZoom    ; a falling rotor can have a divisor over 128
        cp c
        jr c,BazNextZoomBit
BazSubtractZoom:
        sub c
        inc l
BazNextZoomBit:
        djnz BazDivideZoom
        ret                     ; quotient HL, remainder A, divisor C
HeliInBox:
        ; $3AA6..$3B34 marks both native coordinates invalid if either
        ; lies outside its gate. The unsigned -16 lower bound in $9272
        ; and $6A20 also excludes targets in the first 16 native pixels.
        ld a,d
        or a
        ret nz
        ld a,e
        sub 8
        cp 240
        jr nc,BazHeliMiss
        push hl
        ld bc,16
        add hl,bc
        ld a,h
        or a
        pop hl
        ret nz
        push hl
        ld hl,(HeliTargetX)
        ld a,h
        or a
        jr nz,HeliBoxOutside
        ld a,l
        sub 16
        cp 232
        jr nc,HeliBoxOutside
        ld hl,(HeliTargetY)
        add hl,bc
        ld a,h
        or a
        jr nz,HeliBoxOutside
        ld a,l
        cp 240
        jr nc,HeliBoxOutside
        pop hl
        push de
        ld de,(HeliTargetY)
        or a
        sbc hl,de
        ld de,16
        add hl,de
        pop de
        ld a,h
        or a
        ret nz
        ld a,l
        cp 33
        ret nc
        ex de,hl
        ld de,(HeliTargetX)
        or a
        sbc hl,de
        ld de,16
        add hl,de
        ld a,h
        or a
        ret nz
        ld a,l
        cp 33
        ret
HeliBoxOutside:
        pop hl
        or a
        ret

; Each fragment moves in world space. Diagonal components at $9062 and
; $90aa are +/-724 in 8.8 units. The stationary blast is their common origin.
BazFragBit equ 0c190h
BazProjectFragments:
        ld a,1
        ld (BazFragBit),a
        ld ix,BazFragments
        ld c,0
BazProjectOne:
        ld (ix+0),0
        ld a,(BazFragMask)
        ld hl,BazFragBit
        and (hl)
        jr z,BazProjectNext
        ld a,(BazXFrac)
        ld b,a
        ld hl,(BazScreenX)
        bit 0,c
        call BazProjectAxis
        ld a,h
        or a
        jr nz,BazProjectNext
        ld (ix+1),l
        ld a,(BazYFrac)
        ld b,a
        ld hl,(BazScreenY)
        bit 1,c
        call BazProjectAxis
        ld a,h
        or a
        jr nz,BazProjectNext
        ld a,l
        cp 212
        jr nc,BazProjectNext
        ld (ix+2),a
        ld a,(BazFragBit)
        ld (ix+0),a
BazProjectNext:
        ld hl,BazFragBit
        sla (hl)
        ld de,3
        add ix,de
        inc c
        ld a,c
        cp 4
        jr nz,BazProjectOne
        ret
BazProjectAxis:
        ld de,(BazFragOffset)
        jr nz,BazAxisAdd
        xor a
        sub e
        ld e,a
        sbc a,a
        sub d
        ld d,a
BazAxisAdd:
        ld a,b
        add a,e
        ld a,d
        adc a,0
        ld e,a
        rlca
        sbc a,a
        ld d,a
        add hl,de
        ret

; E,D are the left/top of the rival's 16x32 body. Carry on hit.
; The four +/-4 samples for the bullet and fragments come from $9436.
ShotHitCar:
        ld a,(ShotTTL)
        or a
        jr nz,ShotHitActive
        ld a,(BazState)
        cp 4
        jr nc,ShotHitActive
        ld a,(PickGear)
        and 4
        ret z
ShotHitActive:
        push hl
        push bc
        push ix
        ld a,(ShotTTL)
        or a
        jr z,ShotHitBlast
        ld a,(ShotX)
        ld c,a
        ld a,(ShotY)
        ld b,a
        ld hl,ShotPointOffsets
        call BazTestPoints
        jr nc,ShotHitBlast
        xor a
        ld (ShotTTL),a
        jr ShotHitFound
ShotHitBlast:
        ld a,(BazState)
        cp 5
        jr c,ShotHitFragments
        call BazCentre
        jr nc,ShotHitFragments
        ld hl,BazBlastOffsets
        ld a,(BazZoom)
        cp 64
        jr nz,BazBlastTest
        ld hl,BazLargeEvenOffsets
        ld a,(Frames)
        rrca
        jr nc,BazBlastTest
        ld hl,BazLargeOddOffsets
BazBlastTest:
        call BazTestPoints
        jr c,ShotHitFound
ShotHitFragments:
        ld a,(BazFragMask)
        or a
        jr z,ShotHitShield
        ld ix,BazFragments
        ld h,4
ShotHitFragment:
        ld a,(ix+0)
        or a
        jr z,ShotHitNext
        ld c,(ix+1)
        ld b,(ix+2)
        push hl
        ld hl,ShotPointOffsets
        call BazTestPoints
        pop hl
        jr nc,ShotHitNext
        ld a,(ix+0)
        cpl
        ld hl,BazFragMask
        and (hl)
        ld (hl),a
        ld (ix+0),0
        jr ShotHitFound
ShotHitNext:
        inc ix
        inc ix
        inc ix
        dec h
        jr nz,ShotHitFragment
ShotHitShield:
        ld a,(PickGear)
        and 4
        jr z,ShotHitExit
        ld a,(DriveAirborne)
        or a
        jr nz,ShotHitExit
        ld a,(PlayerX)
        add a,8
        ld c,a
        ld b,PlayerY
        ld hl,ShieldPointOffsets
        call BazTestPoints
        jr ShotHitExit
ShotHitFound:
        scf
ShotHitExit:
        pop ix
        pop bc
        pop hl
        ret

; Native collision points use lateral, longitudinal coordinates; Y grows down here.
; $9322 checks both shield emitters against traffic with the four points
; at $9426. On the ground their centres are (-7,-9) and (+6,-9).
ShieldPointOffsets:   db -7,-17,1,-9,-7,-1,-15,-9,6,-17,14,-9,6,-1,-2,-9,128
ShotPointOffsets:     db 0,-4,4,0,0,4,-4,0,128
BazBlastOffsets:      db 0,-16,16,0,0,0,-16,0,128
BazLargeEvenOffsets:  db 0,-32,0,-16,32,0,16,0,128
BazLargeOddOffsets:   db 0,0,-16,0,-32,0,0,16,128
BazTestPoints:
        ; Reject distant boxes first. The subsequent byte subtractions wrap
        ; at screen edges. A fragment leaving X=0 must never hit X=247.
        ld a,c
        sub e
        jr nc,BazPointRangeX
        neg
BazPointRangeX:
        cp 48                   ; 32 px largest attack offset + 16 px chassis
        ret nc
        ld a,d
        cp 228                  ; enemy tops -28..-1 remain visible at the top
        jr c,BazCompareTop
        neg
        add a,b
        jr BazPointRangeY
BazCompareTop:
        ld a,b
        sub d
        jr nc,BazPointRangeY
        neg
BazPointRangeY:
        cp 64                   ; 32 px attack offset + 32 px chassis height
        ret nc
BazPointLoop:
        ld a,(hl)
        cp 128
        ret z
        add a,c
        inc hl
        sub e
        cp 16
        jr nc,BazPointMiss
        ld a,b
        add a,(hl)
        sub d
        cp 32
        ret c
BazPointMiss:
        inc hl
        jr BazPointLoop

; B,C = main object's centre. Carry when projectable onto the active display.
BazCentre:
        ld hl,(BazScreenX)
        ld a,h
        or a
        ret nz
        ld c,l
        ld hl,(BazScreenY)
        ld a,h
        or a
        ret nz
        ld b,l
        ld a,l
        cp 212
        ret

; IX points at the next free SAT record. Advance IX by the emitted records.
ShotDraw:
        ld a,(ShotTTL)
        or a
        jr z,BazDraw
        ld b,1
        call WeaponHasRoom
        jr nc,BazDraw
        ld a,(ShotY)
        sub 9
        ld (ix+0),a
        ld (ix+1),4
        ld a,(ShotX)
        sub 8
        ld (ix+2),a
        sbc a,a
        and 3
        or 040h
        ld (ix+3),a
        ld de,4
        add ix,de
BazDraw:
        ld a,(BazState)
        cp 2
        ret c
        call BazCentre
        jr nc,BazDrawParts
        ld d,b
        ld e,c
        ld a,(BazZoom)
        ld c,a
        ld a,(BazState)
        sub 5
        jr nc,BazDrawBlast
        ld a,WeaponPoseShell
        jr BazDrawOne
BazDrawBlast:
        add a,WeaponPoseBlast0
BazDrawOne:
        call DrawWeaponSprite
BazDrawParts:
        ld a,(BazFragMask)
        or a
        ret z
        ld hl,BazFragments
        ld b,4
BazDrawPart:
        ld a,(hl)
        inc hl
        ld e,(hl)
        inc hl
        ld d,(hl)
        inc hl
        or a
        jr z,BazDrawNext
        ld a,WeaponPoseFragLeft+4
        sub b
        push bc
        push hl
        ld hl,BazZoom
        ld c,(hl)
        call DrawWeaponSprite
        pop hl
        pop bc
BazDrawNext:
        djnz BazDrawPart
        ret
