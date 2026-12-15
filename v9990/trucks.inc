; The tanker shares position, velocity and heading offsets 1..9 with PursuitMove.
; Its two type-02 sections are rigid links to the tractor ($F022), not extra AI slots.
TruckSlots   equ 0d500h
TruckSize    equ 26
TruckNext    equ TruckSlots+2*TruckSize
TruckTrigger equ TruckNext+2
TruckCount   equ TruckTrigger+2
TruckX       equ TruckCount+1    ; signed viewport centre of the cab
TruckY       equ TruckX+2
TruckReset:
        xor a
        ld (TruckCount),a
        ld (TruckSlots),a
        ld (TruckSlots+TruckSize),a
        ld hl,TruckList
        ld (TruckNext),hl
        ld a,ActorLogicBank
        ld (BankReg),a
        ld hl,(TruckList)
        ld (TruckTrigger),hl
        ret
TruckStep:
        ld a,(Stage)
        or a
        ret nz
        ld a,(TruckCount)
        or a
        jr nz,TruckMap
        ld hl,(Distance)
        ld de,(TruckTrigger)
        or a
        sbc hl,de
        ret c
TruckMap:
        ld a,ActorLogicBank
        ld (BankReg),a
        call TruckTick
        ld a,(TruckCount)
        or a
        ret z
        ld a,(Frames)
        and 15
        ret nz
        ; $F092/$26D2 queue logical $13 once per 16 ticks across all cabs.
        ; The command list at $257C contains the captured SCC effect $7B.
        push af
        ld a,07bh
        jp AudioEffect
