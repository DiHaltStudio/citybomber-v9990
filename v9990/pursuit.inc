; $EC36 allocates two of these special cars independently of normal traffic.
PursuitSlots     equ 0d000h
PursuitSize      equ 22
PursuitEvent     equ PursuitSlots+2*PursuitSize
PursuitPlayerX   equ PursuitEvent+2
PursuitPlayerY   equ PursuitPlayerX+2
PursuitXY        equ PursuitPlayerY+2
PursuitEnabled   equ PursuitXY+2
PursuitMarkCount equ PursuitEnabled+1
PursuitShellCount equ PursuitEnabled+2
PursuitShells    equ 0d080h      ; ten 12-byte projectiles, through $D0F7
PursuitMarks     equ 0d040h      ; ten stationary type-17 actors, five bytes each

PursuitReset:
        xor a
        ld (PursuitSlots),a
        ld (PursuitSlots+PursuitSize),a
        ld (PursuitEnabled),a
        ld (PursuitMarkCount),a
        ld (PursuitShellCount),a
        ld hl,PursuitMarks
        ld (hl),a
        ld de,PursuitMarks+1
        ld bc,49
        ldir
        ld hl,PursuitShells
        ld (hl),a
        ld de,PursuitShells+1
        ld bc,119
        ldir
        ld a,(Stage)
        ld hl,PursuitList2
        cp 2
        jr z,PursuitEnable       ; freeway uses its own two patrol drivers
        cp 1
        jr z,PursuitEnable
        ld hl,PursuitList4
        cp 3
        ret nz
PursuitEnable:
        ld (PursuitEnabled),a
        ld (PursuitEvent),hl
        ret
PursuitStep:
        ld a,(PursuitEnabled)
        or a
        ret z
        ld a,ActorLogicBank
        ld (BankReg),a
        jp PursuitTick

; BC transverse coordinate, HL longitudinal coordinate.
ActorMaterial:
        call WorldMaterial
        jr PursuitRestoreValue

; EnemyWorldCell also works for a coordinate outside the current viewport.
PursuitRoad:
        push ix
        push iy
        pop ix
        ld a,(EnemyPage)
        ld (BankReg),a
        call EnemyWorldCell
        pop ix
        and 7
PursuitRestoreValue:
        ld e,a
        ld a,ActorLogicBank
        ld (BankReg),a
        ld a,e
        ret
PursuitGunSound:
        call AudioEnemyShell
        jr PursuitRestore
PursuitShellDamage:
        call ImpactCrashPlayer
        jr PursuitRestore
PursuitCrashSound:
        call AudioExplosion
        jr PursuitRestore
PursuitBumpSound:
        call AudioTouch
        jr PursuitRestore
PursuitDrawShellFlare:
        ; The weapon renderer pages in the player art before returning.
        call DrawWeaponSprite
PursuitRestore:
        ld a,ActorLogicBank
        ld (BankReg),a
        ret
