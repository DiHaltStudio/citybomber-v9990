; Race clock in the same byte order as the 68000 at $80492.
StageMinutes     equ 0c160h
StageSeconds     equ 0c161h
StageTenths      equ 0c162h
StageMillisPair  equ 0c163h
StageBonusSecs   equ 0c164h
StageBonusCents  equ 0c165h
GateTicks        equ 0c166h

StageLap         equ 0c168h          ; $8049b, saturated difficulty index
GateStep         equ 0c169h          ; packed decimal .130 / .260 / .520
GateCoast        equ 0c08ah          ; scripted last-course approach
ScoreTotal       equ 0c1c0h          ; four packed BCD bytes, most significant first
ScoreHigh        equ 0c1c4h
ScoreResultBonus equ 0c1c8h
ScoreResultClock equ 0c1cch          ; independent countdown over the airport scene
ScoreGatePending equ 0c1d0h
StageKills        equ 0c1d2h          ; $800ed, decimal rival count for the next limit
StageInitialTime  equ 0c1d3h          ; starting m:ss.cc
StageElapsed      equ 0c1d6h          ; LAP on the result screen, m:ss.cc
ScoreDirty       equ 0c1d1h

ScoreNewGame:
        ld hl,0
        ld (ScoreTotal),hl
        ld (ScoreTotal+2),hl
        ld a,1
        ld (ScoreDirty),a
        ret

; $162A8 queues $0900. Four ABCD in $1620 add 00000735 to the player score.
ScoreCarOrPickup:
        push af
        push bc
        push de
        push hl
        ld de,ScoreCarValue+3
        jr ScoreActorAward
ScoreSpecial2k:                  ; type 07 queues $0901 at $10112
        push af
        push bc
        push de
        push hl
        ld de,ScoreType7Value+3
        jr ScoreActorAward
ScoreHelicopter:
ScoreSpecial10k:                 ; same $0902 from a type-04 defeat at $F3CA
        push af
        push bc
        push de
        push hl
        ld de,ScoreHeliValue+3
ScoreActorAward:
        call ScoreAdd
        pop hl
        pop de
        pop bc
        pop af
        ret
ScoreCarValue: db 0,0,7,035h
ScoreType7Value: db 0,0,020h,0
ScoreHeliValue: db 0,1,0,0       ; $18162 queues $0902 when the downed helicopter finishes

; DE points to the least significant pair of the award, as at $15EE.
ScoreAdd:
        ld hl,ScoreTotal+3
        ld b,4
        or a
ScoreAddPair:
        ld a,(de)
        adc a,(hl)
        daa
        ld (hl),a
        dec de
        dec hl
        djnz ScoreAddPair
        ld a,1
        ld (ScoreDirty),a
        ld de,ScoreTotal
        ld hl,ScoreHigh
        ld b,4
ScoreCompareHigh:
        ld a,(de)
        cp (hl)
        ret c
        jr nz,ScoreSetHigh
        inc de
        inc hl
        djnz ScoreCompareHigh
        ret
ScoreSetHigh:
        ld hl,ScoreTotal
        ld de,ScoreHigh
        ld bc,4
        ldir
        ret

; $1a974 subtracts the remaining centiseconds from the starting clock.
ScoreArmGate:
        ld a,(StageTenths)
        rlca
        rlca
        rlca
        rlca
        ld b,a
        ld a,(StageMillisPair)
        rrca
        rrca
        rrca
        rrca
        and 15
        or b
        ld b,a
        ld a,(StageInitialTime+2)
        sub b
        daa
        ld (StageElapsed+2),a
        ld a,(StageSeconds)
        ld b,a
        ld a,(StageInitialTime+1)
        sbc a,b
        daa
        jr nc,StageElapsedSecond
        add a,060h
        daa
        scf
StageElapsedSecond:
        ld (StageElapsed+1),a
        ld a,(StageMinutes)
        ld b,a
        ld a,(StageInitialTime)
        sbc a,b
        daa
        ld (StageElapsed),a
        ld hl,0
        ld (ScoreResultBonus),hl
        ld (ScoreResultBonus+2),hl
        ld hl,(StageMinutes)
        ld (ScoreResultClock),hl
        ld hl,(StageTenths)
        ld (ScoreResultClock+2),hl
        ld a,1
        ld (ScoreGatePending),a
        ret
ScorePrizeStep:
        ld de,(GateStep)
        ld hl,ScoreResultBonus+3
        ld a,(hl)
        add a,e
        daa
        ld (hl),a
        dec hl
        ld a,(hl)
        adc a,d
        daa
        ld (hl),a
        ret nc
        dec hl
        ld a,(hl)
        adc a,0
        daa
        ld (hl),a
        ret
ScorePayGate:
        ld a,(ScoreGatePending)
        or a
        ret z
        xor a
        ld (ScoreGatePending),a
        ld de,ScoreResultBonus+3
        jp ScoreAdd

; Paying out a skipped result uses precisely the same steps as watching it.
ScoreFinishGate:
        ld a,(ScoreGatePending)
        or a
        ret z
        ld hl,StageMinutes
        ld a,(Phase)
        cp 4
        jr nz,ScoreFinishClock
        ld hl,ScoreResultClock
ScoreFinishClock:
        push hl
        call StageRollClock
        pop hl
        ld a,(hl)
        inc hl
        or (hl)
        inc hl
        or (hl)
        inc hl
        or (hl)
        jr z,ScorePayGate
        dec hl
        dec hl
        dec hl
        jr ScoreFinishClock

; GateTicks is held at 303 for each BCD subtraction. The five 68000
; results use the same substate sequence after the runway film.
StageResultTick:
        ld hl,(GateTicks)
        ld de,440                 ; ordinary gate +64
        or a
        sbc hl,de
        jr nz,StageResultCount
        ld a,(Phase)
        cp 2
        call z,AudioGate
        jr StageResultAdvance
StageResultCount:
        ld hl,(GateTicks)
        ld de,303
        or a
        sbc hl,de
        jr nz,StageResultAfter
        ld hl,StageMinutes
        ld a,(Phase)
        cp 4
        jr nz,StageResultClock
        ld hl,ScoreResultClock
StageResultClock:
        push hl
        ld a,(hl)
        inc hl
        or (hl)
        inc hl
        or (hl)
        inc hl
        or (hl)
        pop hl
        jr z,StageResultAdvance
        call StageRollClock
        call AudioTallyPulse
        ret
StageResultAfter:
        ld hl,(GateTicks)
        ld a,h
        or a
        jr z,StageResultNext
        dec a
        jr nz,StageResultAdvance
        ld a,l
        cp 302-256                ; $1ae40
        call z,AudioResultChime
        ld hl,(GateTicks)
        ld de,301                 ; $1ae6c, one tick after the confirmation
        or a
        sbc hl,de
        call z,ScorePayGate
        jr StageResultAdvance
StageResultNext:
        ld a,l
        cp 240                    ; $1ae96 displays the base limit
        jr z,StageResultSound
        cp 210                    ; $1b28e adds ENEMY x TIME
        jr nz,StageResultAdvance
StageResultSound:
        call AudioResultChime
StageResultAdvance:
        ld hl,(GateTicks)
        dec hl
        ld (GateTicks),hl
        ret

; A = bonus seconds, D = base seconds, B = base minutes (packed BCD).
; Return a normalised m:ss in B:A, including sums above 99 seconds.
AddBonusTime:
        add a,d
        daa
        jr nc,BonusCheckMinute
        add a,040h
        daa
        call BonusIncMinute
BonusCheckMinute:
        cp 060h
        ret c
        sub 060h
        daa
BonusIncMinute:
        ld c,a
        ld a,b
        add a,1
        daa
        ld b,a
        ld a,c
        ret

; Confirmed eligible enemy defeat, $16270..$1629C. Preserve registers/flags
; so both the contact and projectile handlers can call this inline.
StageAwardEnemy:
        call ScoreCarOrPickup
        push af
        ld a,(StageKills)
        add a,1
        daa
        ld (StageKills),a
        ld a,(StageBonusCents)
        add a,020h
        daa
        ld (StageBonusCents),a
        jr nc,StageBonusDone
        ld a,(StageBonusSecs)
        adc a,0
        daa
        ld (StageBonusSecs),a
StageBonusDone:
        pop af
        ret

; $2FFC..$3084 subtracts 17 decimal milliseconds per active game tick.
; Zero saturates on underflow. TIME UP follows on the next tick.
StageTick:
        ld a,(Phase)
        cp 1
        ret nz
        ld a,(GateCoast)
        or a
        ret nz
        ld hl,StageMinutes
        ld a,(hl)
        inc hl
        or (hl)
        inc hl
        or (hl)
        inc hl
        or (hl)
        jr z,StageTimeUp
        ld a,(hl)
        sub 017h
        daa
        ld (hl),a
        ret nc
        dec hl
        dec (hl)
        ret p
        ld (hl),9
        dec hl
        ld a,(StageMinutes)     ; $3086 tests the clock before the BCD borrow
        or a
        jr nz,StageBorrowSecond
        ld a,(hl)
        cp 021h
        call c,AudioTimeWarning
StageBorrowSecond:
        ld a,(hl)
        sub 1
        daa
        ld (hl),a
        ret nc
        ld (hl),059h
        dec hl
        ld a,(hl)
        sub 1
        daa
        ld (hl),a
        ret nc
        ld hl,0
        ld (StageMinutes),hl
        ld (StageTenths),hl
        ret
StageTimeUp:
        call AudioTimeUp
        ld a,160
        ld (GameOverTicks),a
        ld a,3
        ld (Phase),a
        ret

; The $0D world event at $12D8A starts the chase home on the last course.
; The board dispatches it when camera Y + $150 reaches $8C00.
StageApproach:
        ld a,(Stage)
        cp 4
        ret nz
        ld a,(GateCoast)
        or a
        ret nz
        ld hl,(Distance)
        ld de,08ab0h
        or a
        sbc hl,de
        ret c
        ld a,1
        ld (GateCoast),a
        jp EndingStart

StageEndingDrive:
        ld hl,(Distance)
        ld de,09580h
        or a
        sbc hl,de
        ld a,6
        jr c,StageCoastRate
        dec a
StageCoastRate:
        ld (Rate),a
        ld h,a
        ld l,0
        ld (DriveSpeed),hl
        ret

StageAtGate:
        ld (Distance),de         ; clamp at the actual goal before freezing scroll
        ld a,(TimeBonusCheat)
        or a
        jr z,StageNormalBonus
        ld a,(StageBonusSecs)
        add a,059h
        daa
        ld (StageBonusSecs),a
StageNormalBonus:
        call ScoreArmGate
        ; $1A948 selects the results roll speed from time remaining.
        ld a,(StageMinutes)
        or a
        ld de,00520h
        jr nz,StageRoll
        ld a,(StageSeconds)
        cp 020h
        ld de,00260h
        jr nc,StageRoll
        ld de,00130h
StageRoll:
        ld (GateStep),de
        ld a,(Stage)
        cp 4
        jr z,StageLapComplete
        ld a,2
        ld (Phase),a
        ld hl,503
        ld (GateTicks),hl
        ret
StageLapComplete:
        ld a,4
        ld (Phase),a
        ld hl,1296                ; +142 tally steps gives 1438 ticks in the INP
        ld (GateTicks),hl
        ret

; $1ACE6 consumes the decimal clock while a finished run is tallied.
; The arcade resets the tenths digit to nine on a borrow.
StageRollTime:
        ld hl,StageMinutes
StageRollClock:
        ld a,(hl)
        inc hl
        or (hl)
        inc hl
        or (hl)
        inc hl
        or (hl)
        ret z
        push hl
        call ScorePrizeStep       ; $1AD82, even the last tick pays the full step
        pop hl
        ld de,(GateStep)
        ld a,(hl)
        sub e
        daa
        ld (hl),a
        dec hl
        ld a,(hl)
        sbc a,d
        daa
        ld (hl),a
        ret nc
        ld (hl),9
        dec hl
        ld a,(hl)
        sub 1
        daa
        ld (hl),a
        ret nc
        ld (hl),059h
        dec hl
        ld a,(hl)
        sub 1
        daa
        ld (hl),a
        ret nc
        xor a
        ld (hl),a
        inc hl
        ld (hl),a
        inc hl
        ld (hl),a
        inc hl
        ld (hl),a
        ret

; HL = first low byte of seven consecutive P1 name-table entries (m:ss.cc).
StageWriteTime:
        ld a,(StageMinutes)
        call StageDigit
        ld (hl),68
        inc hl
        inc hl
        ld a,(StageSeconds)
        call StageHighDigit
        ld a,(StageSeconds)
        call StageDigit
        ld (hl),69
        inc hl
        inc hl
        ld a,(StageTenths)
        call StageDigit
        ld a,(StageMillisPair)
StageHighDigit:
        rrca
        rrca
        rrca
        rrca
StageDigit:
        and 15
        add a,32
        ld (hl),a
        inc hl
        inc hl
        ret

StageTimes:
        dw 00002h,00002h,05000h,05001h,00002h
        dw 05001h,05001h,04500h,04001h,05001h
        dw 03001h,04501h,04000h,03501h,04501h
        dw 02501h,04001h,03500h,03001h,04001h
        dw 02001h,03501h,03000h,02501h,03501h
        dw 01501h,03001h,02500h,02001h,03001h
        dw 01001h,02501h,02000h,01501h,02501h
        dw 00501h,02001h,01500h,01001h,02001h
