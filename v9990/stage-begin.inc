; $B9E4 uses difficulty + lap (max 7), then stage ID. Each word below
; carries minutes in its low byte and packed decimal seconds in its high byte.
StageBegin:
        ld a,(StageLap)
        ld l,a
        add a,a
        add a,a
        add a,l                 ; 5 courses per lap
        ld hl,Stage
        add a,(hl)
        add a,a
        ld l,a
        ld h,0
        ld de,StageTimes
        add hl,de
        ld b,(hl)
        inc hl
        ld d,(hl)
        ld a,(StageBonusSecs)
        call AddBonusTime
        ld (StageSeconds),a
        ld a,b
        ld (StageMinutes),a
        ld hl,(StageMinutes)
        ld (StageInitialTime),hl
        ld a,(StageBonusCents)  ; $1B054 shifts packed hundredths left 4
        ld (StageInitialTime+2),a
        rrca
        rrca
        rrca
        rrca
        ld b,a
        and 15
        ld (StageTenths),a
        ld a,b
        and 0f0h
        ld (StageMillisPair),a
        xor a
        ld (StageKills),a
        ld (GateCoast),a
        ld (StageBonusSecs),a
        ld (StageBonusCents),a
        inc a
        ld (Phase),a
        ret
