; City Bomber / MSX + V9990 P1 / ASCII16, 256 x 16 KiB.
;
; Assembly root. pack.py emits banks.inc, banks.bin and the resource sizes
; before this file is assembled. Include files at the end share the symbolic
; RAM definitions below; they are not independent translation units.
;
; Bank 0 is fixed at $4000-$7FFF. BankReg selects the data/code window at
; $8000-$BFFF. Scratch code copied to RAM may switch that window; a pointer
; into it is valid only while its owning bank is selected. PanelSelect and
; the graphics/audio wrappers are the handoff points between owners.
;
; The main loop stages game state and the SAT in RAM, then publishes video
; state during VBlank. Do not add BIOS calls or EI inside an upload chain:
; DI/EI are not nested and the mapper and V9990 address counter are shared.
; General routines may clobber AF/BC/DE/HL unless their local contract says
; otherwise; routines preserving IX/IY or alternate registers say so locally.
;
; BIOS text initialization belongs to the startup panel, before takeover.
; After SlotReady the gameplay renderer targets only the V9990.
; See docs/DESIGN.md and docs/SOURCE_GUIDE.md for bank, RAM and module ownership.
        org 04000h
        db "AB"
        dw Boot
        ds 12,0
        jp WaitFreshBlank          ; $4010, also callable from banked panel code
        jp AddBonusTime            ; $4013, next-course clock on the panel
        include "ranch-experiment.inc"

; Bank zero contains the engine. Banked graphics are read through page 2.
BankReg     equ 07000h
Vram        equ 060h
RegData     equ 063h
RegSelect   equ 064h
GameOverTicks equ 0c000h     ; $2C62: 160 half-rate ticks
TimeBonusCheat equ 0c014h    ; latched once when leaving the boot cover
BootCpuMode equ 0c013h       ; panel selects $81 for R800, zero for Z80
Phase       equ 0c001h       ; title, driving, results, timeout, ending, opening, start signal
Keys        equ 0c002h
Pressed     equ 0c003h
PlayerX     equ 0c004h       ; left edge of the 16-pixel chassis
Rate        equ 0c005h
Distance    equ 0c006h
RowsLoaded  equ 0c008h
GateExitFrac equ 0c00ah
GateExitTravel equ 0c00bh    ; screen displacement of the car past the finish
Cooldown    equ 0c00ch
Frames      equ 0c00dh
Late        equ 0c00fh
OldStart    equ 0c011h
StartPress  equ 0c012h
CarList     equ 0c300h       ; ten x/y/pose/identity records
SatBuffer   equ 0c400h
ScrollNext  equ 0c090h
CarPose     equ 0c092h
CarID       equ 0c093h
GameShift   equ 32
SatCount    equ 0c094h
HudBuffer   equ 0c040h
Stage       equ 0c080h
OrderPage   equ 0c081h
RowsPage    equ 0c082h
RouteEnd    equ 0c083h
FireHeld    equ 0c088h
FireEdge    equ 0c089h
Hits        equ 0c08dh
PlayerY     equ 130+GameShift         ; centre relative to the 16-pixel upper crop

Boot:
        di
        xor a
        ld (0f3dbh),a             ; BIOS CLIKSW, leave sound to the OPL4
        ld sp,0f300h
        ; Copy the live page-1 mapping into page 2. In an expanded slot,
        ; temporarily expose its secondary register at $FFFF via page 3.
        ; DI is in force. Do not touch the stack until page 3 is restored.
        in a,(0a8h)
        ld b,a
        rrca
        rrca
        and 3
        ld e,a
        ld d,0
        ld hl,0fcc1h
        add hl,de
        add a,a
        add a,a
        add a,a
        add a,a
        ld c,a
        ld a,b
        and 0cfh
        or c
        ld d,a                  ; final primary selection
        bit 7,(hl)
        jr z,MapCartridge
        ld a,c
        rlca
        rlca
        ld c,a
        ld a,d
        and 03fh
        or c
        out (0a8h),a
        ld a,(0ffffh)
        cpl
        ld b,a
        and 0ch
        add a,a
        add a,a
        ld c,a
        ld a,b
        and 0cfh
        or c
        ld (0ffffh),a
        ld e,a
        ld a,d
        out (0a8h),a
        ld bc,4
        add hl,bc
        ld (hl),e               ; keep the BIOS secondary-slot mirror in sync
        jr CartridgeMapped
MapCartridge:
        ld a,d
        out (0a8h),a
CartridgeMapped:
        xor a
        ld hl,GameOverTicks
        ld (hl),a
        ld de,GameOverTicks+1
        ld bc,SatUsed+1-GameOverTicks
        ldir
        call PanelSelect
        call 08018h               ; SCREEN 0, V9990 probe and boot key
SlotReady:                        ; the original VDP is idle from here on
        ; The studio ident runs once from scratch RAM while it pages its bitmap
        ; and sample bank through $8000. Title/continues do not enter this path.
        ld a,PlayerArtBank
        ld (BankReg),a
        ld hl,StudioROM
        ld de,StudioOpening
        ld bc,StudioEnd-StudioOpening
        ldir
        call StudioOpening
        ld a,PlayerArtBank
        ld (BankReg),a
        ld hl,PlayfieldROM
        ld de,PlayfieldRAM
        ld bc,PlayfieldEnd-PlayfieldRAM
        ldir
        ld a,2
        out (067h),a
        xor a
        out (067h),a
        ld a,6
        out (RegSelect),a
        ld hl,Registers
        ld b,23
        ld c,RegData
        otir
        call WaitFreshBlank
        ld a,14
        out (RegSelect),a
        xor a
        out (RegData),a
        ld hl,PaletteData
        ld bc,0c061h
        otir
        ld a,4
        ld hl,0
        call SetAddress
        ld hl,FontChunks
        call UploadChunks
        ld a,4
        ld hl,02c00h               ; plane B, first tile after the result-panel font
        call SetAddress
        ld hl,ProgressTilesChunks
        call UploadChunks
        call PanelSelect
        call 08000h              ; permanent plane B result glyphs
        ld a,3
        ld hl,0
        call SetAddress
        ld hl,CarsChunks
        call UploadChunks
        ld a,3
        ld hl,04000h
        call SetAddress
        ld hl,BlueTurnsChunks
        call UploadChunks
        ld a,3
        ld hl,05000h
        call SetAddress
        ld hl,ExplosionChunks
        call UploadChunks
        ld a,3
        ld hl,05800h
        call SetAddress
        ld hl,RivalPatternsChunks
        call UploadChunks
        ld a,3
        ld hl,07800h
        call SetAddress
        ld hl,GrassCharsChunks
        call UploadChunks
        ld a,7
        ld hl,0e000h
        call SetAddress
        call PanelSelect
        call 08044h               ; clear the title's HUD plane before first use
        xor a
        ld (AudioOn),a
        ld (AudioBooted),a
        ld (AudioStatus),a
        ld (GaugeOn),a
Title:
        call AudioTitle
        ld a,255
        ld (HudPhase),a
        xor a
        ld (Phase),a
        call ScreenOff
        call HideSprites
        call PanelSelect
        call 0801eh              ; clear GAME OVER and draw the current high score
        ld hl,PaletteData+96
        call LoadUpperColors
        call ResetScroll
        ld a,11             ; B = palette 2, A = palette 3
        call SelectPal
        xor a
        ld hl,0
        call SetAddress
        ld hl,LogoChunks
        call UploadChunks
        ld a,7
        ld hl,0c000h
        call SetAddress
        ld hl,TitleMapChunks
        call UploadChunks
        call ShowScene
        ld a,(AudioBooted)
        or a
        jr nz,TitleReady
        inc a
        ld (AudioBooted),a
        call AudioInit
        call PanelSelect
        call 0801bh               ; switch CPU after the Z80-paced sample uploads
        ld a,255
        ld (HudPhase),a
TitleReady:
        ld a,1                    ; discard the IRQ latched during title loading
        out (066h),a
; One top-level frame. Video publication and logic are deliberately separate:
; a slow logic frame must not expose a half-written scroll/SAT combination.
Main:
        in a,(066h)
        and 1
        jr nz,MainVblank
        call AudioPoll
        jr Main
MainVblank:
        ld a,1
        out (066h),a
        ld a,(Phase)
        or a
        jr nz,PublishGameFrame
        call PanelSelect
        call 08015h               ; title palette at the leading edge of VBlank
        jr PublishFrameHud
PublishGameFrame:
        call Present
PublishFrameHud:
        call PublishHud
FramePublished:
        ld hl,(Frames)
        inc hl
        ld (Frames),hl
        call AudioFrame
        call ReadControls
        ld a,(Phase)
        or a
        jp z,TitleWait
        dec a
        jp z,Race
        ld a,(Phase)
        cp 2
        jr z,QualifiedWait
        cp 4
        jr z,QualifiedWait
        cp 5
        jp z,OpeningWait
        cp 6
        jp z,StageSignalWait
        ; $2C72 holds GAME OVER before the board accepts a new start.
        ld a,(Frames)
        rra
        jp c,DrawHud
        ld hl,GameOverTicks
        dec (hl)
        jp z,Title
        jp DrawHud
QualifiedWait:
        ld a,(GateCoast)
        or a
        jr z,StageAllowStart
        call EndingStep
        ld hl,(GateTicks)
        ld de,1296-55
        or a
        sbc hl,de
        call z,AudioEnding
StageAllowStart:
        call GateExitStep
        call StageResultTick
        call PanelSelect
        ld hl,StageTimes
        call 08009h
        ld a,(StartPress)
        or a
        jr z,StageWaitTimer
        ld a,(Phase)
        cp 4
        jr nz,StartNextCourse
        ld a,(EndingDone)
        or a
        jr nz,StartNextCourse
StageWaitTimer:
        ld hl,(GateTicks)
        ld a,h
        or a
        jp nz,DrawHud
        ld a,l
        cp 46                    ; transfer the last 46 ticks to the launch display
        jp nz,DrawHud
StartNextCourse:
        call ScoreFinishGate
        ld hl,Stage
        inc (hl)
        ld a,(hl)
        cp 5
        jr c,BeginCourse
        xor a
        ld (hl),a
        ld hl,StageLap
        ld a,(hl)
        cp 7
        jr nc,BeginCourse
        inc (hl)
BeginCourse:
        call StartRace
        jp DrawHud
TitleWait:
        ld a,(StartPress)
        or a
        jp z,DrawHud
        xor a
        ld (Stage),a
        ld (StageLap),a
        ld (StageBonusSecs),a
        ld (StageBonusCents),a
        call ScoreNewGame
        ld a,5
        ld (Phase),a
        call OpeningStart
        call AudioTitle
        ld a,05ch
        call AudioRequest
        jp DrawHud
OpeningWait:
        ld a,(StartPress)
        or a
        jr nz,OpeningRace
        call EndingStep
        ld a,(EndingDone)
        or a
        jp z,DrawHud
OpeningRace:
        call StartRace
        jp DrawHud
StageSignalWait:
        call PanelSelect
        call 08006h
        jp nz,DrawHud
StageRelease:
        call 0800ch              ; clear the stage signal and restore rival inks
        ld hl,RivalColors
        call LoadUpperColors
        ld a,1
        ld (Phase),a
        jp DrawHud
; Select banked panel code in page 2. Callers must not retain data pointers
; into the previously selected $8000 window across this call.
PanelSelect:
        ld a,PanelCodeBank
        ld (BankReg),a
        ret
Race:
        ld a,(GateCoast)
        or a
        jr z,RaceUnderControl
        call EndingStep
        call StageEndingDrive
        call AudioMotor
        ld a,(Rate)
        ld e,a
        ld d,0
        ld hl,(Distance)
        add hl,de
        ld (Distance),hl
        ld de,(RouteEnd)
        or a
        sbc hl,de
        call nc,StageAtGate
        jp DrawHud
RaceUnderControl:
        ld a,(PlayerBlast)
        or a
        jr nz,WreckedTick
        call DriveStep
        call AudioMotor
        call AdvanceRoad
        ld a,(Phase)
        cp 2
        jp z,GateExitBegin
        call HorizontalCamera
        call ImpactStep
        call PickStep
        ld a,(PlayerBlast)
        or a
        jr nz,CoastShot
        ld a,(PlayerX)
        add a,8
        ld c,a
        ; $8F28 copies the car's world position. Jump height changes the
        ; arcade zoom divisor, never the distance travelled by the bullet.
        ld b,PlayerY
        ld a,(FireEdge)
        jr UpdateShot
WreckedTick:
        call ImpactStep
        call PickStep
CoastShot:
        xor a                    ; existing projectile can still finish its flight
UpdateShot:
        call ShotStep
        call TrafficStep
        call StageTick
        call StageApproach
DrawHud:
        call WriteHud
        in a,(066h)
        bit 0,a
        jp z,Main
        bit 1,a                   ; R10 at line 220, eight lines into retrace
        jr nz,HoldFrame
        ld a,(Phase)
        dec a
        jr nz,HoldFrame
        ld a,(GateCoast)
        or a
        jr nz,HoldFrame
        ld a,(GaugeOn)
        or a
        jr z,HoldFrame
        ld hl,(SatCount)
        ld de,337                 ; measured transfer budget in the remaining blank
        or a
        sbc hl,de
        jr nc,HoldFrame
        in a,(065h)
        bit 6,a
        jr z,HoldFrame
PresentDuringBlank:
        jp MainVblank
HoldFrame:
        ld hl,(Late)
        inc hl
        ld (Late),hl
        ; This VBlank began during simulation. Keep the published frame
        ; until the next leading edge, so AY and the SAT always change together.
        ld a,1
        out (066h),a
        call AudioFrame            ; the OPL4 still owes four quanta for this field
        jp Main

ReadControls:
        ; Sample joystick 1 and both triggers together. Keep ownership of
        ; interrupts during the frame; a BIOS input call may re-enable them.
        ld a,15
        out (0a0h),a
        in a,(0a2h)
        and 0afh                 ; select port 1 and drive its pin 8 low
        or 3                     ; release port 1 trigger output lines
        out (0a1h),a
        ld a,14
        out (0a0h),a
        in a,(0a2h)
        cpl
        ld d,a
        and 15
        ld l,a
        ld h,0
        ld bc,StickBits
        add hl,bc
        ld a,8
        call KeyRow
        or (hl)
        bit 5,d                  ; joystick B shares the space-bar jump edge
        jr z,MergeKeys
        or 1
MergeKeys:
        ld hl,Keys
        ld b,(hl)
        ld (hl),a
        ld c,a
        ld a,b
        cpl
        and c
        ld (Pressed),a
        ld a,7
        call KeyRow
        and 128
        ld b,a
        ld a,(OldStart)
        cpl
        and b
        ld (StartPress),a
        ld a,b
        ld (OldStart),a
        ld a,4
        call KeyRow
        and 4                    ; M (row 4, bit 2) fires
        bit 4,d                  ; joystick A shares the same fire edge
        jr z,FireKeysReady
        or 4
FireKeysReady:
        ld b,a
        ld a,(FireHeld)
        cpl
        and b
        ld (FireEdge),a
        ld a,b
        ld (FireHeld),a
        ret
StickBits: db 0,32,64,0,16,48,80,16,128,160,192,128,0,32,64,0
KeyRow:
        ld b,a
        in a,(0aah)
        and 0f0h
        or b
        out (0aah),a
        in a,(0a9h)
        cpl
        ret

StartRace:
        call AudioLoadSilence
        call ScreenOff
        xor a
        ld hl,0
        call SetAddress
        ; The descriptor belongs to the fixed bank; UploadChunks changes page 2.
        ld a,(Stage)
        add a,a
        ld l,a
        ld h,0
        ld de,CourseDescriptors
        add hl,de
        ld e,(hl)
        inc hl
        ld d,(hl)
        ex de,hl
        ld de,CourseTiles
        ld bc,CourseSize
        ldir
        ld hl,(CourseTiles)
        call UploadChunks
        ld a,7
        ld hl,0c000h
        call SetAddress
        ld hl,(CourseMap)
        call UploadChunks
        ld hl,(CourseLength)
        ld (RouteEnd),hl
        ld a,(CourseOrder)
        ld (OrderPage),a
        ld a,(CourseRows)
        ld (RowsPage),a
        ld hl,(CoursePalette)
        call WaitFreshBlank
        ld a,14
        out (RegSelect),a
        xor a
        out (RegData),a
        ld bc,03061h
        otir
        ld hl,RivalColors
        call LoadUpperColors
        ld a,8
        call SelectPal
        ld hl,0
        ld (Distance),hl
        ld (Late),hl
        ld hl,GameShift/8
        ld (RowsLoaded),hl
        xor a
        ld (Cooldown),a
        ld (Hits),a
        ld hl,-GameShift
        ld (ScrollNext),hl
        call CameraReset
        ld a,120
        ld (PlayerX),a
        call DriveReset
        call PickStartStage
        call ImpactReset
        call GrassReset
        call EnemyReset
        call PursuitReset
        call TruckReset
        call CowsLoad
        call HelicopterLoad
        call VolcanLoad
        call RoadsideLoad
        call FreewayLoad
        call EndingLoad
        ld a,ActorLogicBank
        ld (BankReg),a
        if RanchDecorCount
        call RanchDecorReset
        endif
        call StageBegin
        call AudioStage
        call TrafficStep
        call Present
        call HideSprites
        call PanelSelect
        call 08003h
ShowScene:
        ; Complete both planes before the next visible field.
        call WriteHud
        call PublishHud
        jp ScreenOn

AdvanceRoad:
        ld a,(Rate)
        or a
        ret z
        ld e,a
        ld d,0
        ld hl,(Distance)
        add hl,de
        ld de,(RouteEnd)
        or a
        sbc hl,de
        jr c,InsideRoute
        jp StageAtGate
InsideRoute:
        add hl,de
        ld (Distance),hl
        ld de,7+GameShift
        add hl,de
        srl h
        rr l
        srl h
        rr l
        srl h
        rr l
        ld de,(RowsLoaded)
        or a
        sbc hl,de
        jp z,ScrollRoad
        ; One entering row at most. Each physical half-page wraps every 32 rows.
        ld hl,(RowsLoaded)
        inc hl
        ld (RowsLoaded),hl
        dec hl
        ld a,l
        cpl
        and 31
        ld e,0
        srl a
        rr e
        or 0c0h
        ld d,a                  ; DE = lower page row offset in $7C000
        add hl,hl
        add hl,hl
        ld a,(OrderPage)
        bit 6,h
        jr z,RoadOrderReady
        inc a
        res 6,h
RoadOrderReady:
        ld (BankReg),a
        set 7,h
        ld c,(hl)
        inc hl
        ld b,(hl)
        ld a,b
        or a
        jp z,ScrollRoad
        inc hl
        ld a,(RowsPage)
        add a,(hl)
        ld (RoadPatchBank),a
        ld (BankReg),a
        ld h,b
        ld l,c
RoadPatch:
        ld a,(hl)
        inc hl
        cp 253
        jr nc,RoadCommand
        ld c,a                  ; physical page in bit 7, column in bits 6..0
        ld b,(hl)
        inc hl
        call RoadWrite
        jr RoadPatch
RoadCommand:
        cp 255
        jp z,ScrollRoad
        ; $FD/$FE select a cached full row from ROM. Write through the
        ; same P1 CPU name-table address path as the partial patches.
        sub 253
        rrca
        ld c,a                  ; column zero, physical half in bit 7
        ld b,128
        push hl
        push bc
        ld h,(hl)
        ld l,0
        srl h
        rr l                    ; HL = 128 * row index
        ld bc,(CourseCacheOffset)
        add hl,bc
        ld a,h
        rlca
        rlca
        and 3
        ld b,a                  ; each $4000 offset advances one ASCII16 bank
        ld a,(CourseCacheBank)
        add a,b
        ld (BankReg),a
        res 6,h
        set 7,h
        pop bc
        call RoadWrite
        ld a,(RoadPatchBank)
        ld (BankReg),a
        pop hl
        inc hl
        jr RoadPatch
RoadWrite:
        xor a
        out (RegSelect),a
        ld a,c
        and 07fh
        or e
        out (RegData),a
        ld a,d
        bit 7,c
        jr z,RoadPageReady
        or 010h
RoadPageReady:
        out (RegData),a
        ld a,7
        out (RegData),a
        ld c,Vram
        bit 2,b
        jr z,RoadBlocks8
        repeat 4
        outi
        endrepeat
        ret z
RoadBlocks8:
        bit 3,b
        jp z,UploadBlocks16
        repeat 8
        outi
        endrepeat
        ret z
        jp UploadBlocks16
        if RanchDecorCount
; HL = four clean tile rows, E = first world tile row, C = name-table
; column with page bit, B nonzero when the middle strip occurs twice.
RanchEraseDecor:
        ld a,(HedgeRestoreBank)
        ld (BankReg),a
RanchEraseWait:
        in a,(065h)
        rrca
        jr c,RanchEraseWait
        ld a,4
RanchEraseRow:
        push af
        push de
        push bc
        ld a,25
        sub e
        and 31
        ld e,0
        srl a
        rr e
        or 0c0h
        ld d,a
        ld a,b
        or a
        ld b,8
        jr z,RanchEraseSingle
        push de
        push hl
        push bc
        call RoadWrite
        pop bc
        pop hl
        pop de
        set 7,c
RanchEraseSingle:
        call RoadWrite
        pop bc
        pop de
        inc e
        pop af
        dec a
        jr nz,RanchEraseRow
        jp HeliRestoreBank
        endif
ScrollRoad:
        ld de,(Distance)
        ld hl,-GameShift
        or a
        sbc hl,de
        ld (ScrollNext),hl
        ret

; Publish AY before any BIOS call or tile transfer. The V9990 latches the
; high byte at frame start; the low byte takes effect immediately.
Present:
        ld a,(Phase)
        cp 3
        ret z                   ; game over freezes the last published road
        cp 6
        ret z
        cp 5
        jp z,EndingPresent
        cp 2
        jr nz,PresentScene
        ld a,(0cfc0h)            ; once the tally covers the road the SAT stays hidden
        or a
        ret nz
PresentScene:
        ld a,(GateCoast)
        or a
        jp nz,EndingPresent
        ld hl,(ScrollNext)
        ld a,17
        out (RegSelect),a
        ld a,l
        out (RegData),a
        ld hl,(CameraWorld)
        ld a,h
        or a
        jr nz,RoadScrollUpper
        ld a,(Stage)
        cp 2                    ; freeway needs only the upper name-table page
        ld a,040h               ; wrap AY within the selected 256-pixel half
        jr nz,RoadScrollPage
RoadScrollUpper:
        ld a,041h
RoadScrollPage:
        out (RegData),a
        ld a,l
        and 7
        out (RegData),a         ; R19: fine X
        ld a,l
        srl h
        rra
        rrca
        rrca
        and 63
        out (RegData),a         ; R20: all six column bits of the P1 plane
        call HelicopterPresent
        call VolcanPresent
        call JumpPresent
        ld a,3
        ld hl,0fe00h
        call SetAddress
        ld a,(HeliSatBytes)
        or a
        jr nz,PublishHeliForeground
        ld hl,SatBuffer
        ld de,(SatCount)
SatWriteRange:
        ld c,Vram
        ld b,e
        ld a,e
        and 15
        jr z,SatBlocks
SatRemainder:
        outi
        outi
        outi
        outi
        sub 4
        jr nz,SatRemainder
SatBlocks:
        ld a,b
        or a
        call nz,UploadBlocks16
        ld a,d
        or a
        ret z
        ld b,0                    ; one full page left
; Write 16-byte blocks at Z80 speed, B=byte count (0 means 256).
UploadBlocks16:
        repeat 16
        outi
        endrepeat
        jp nz,UploadBlocks16
        ret
PublishHeliForeground:
        ; Lower SAT indices win. Stream the hull first, then the original
        ; prefix and tail, without copying or changing the simulation order.
        ld e,a
        ld d,0
        ld hl,(HeliSatFirst)
        call SatWriteRange
        ld hl,(HeliSatFirst)
        ld de,SatBuffer
        or a
        sbc hl,de
        ex de,hl
        call SatWriteRange
        ld hl,(SatCount)
        ld de,SatBuffer
        add hl,de
        ld de,(HeliSatPast)
        or a
        sbc hl,de
        ex de,hl
        jr SatWriteRange
ResetScroll:
        ld a,17                    ; plane A, AY and AX in R17..20
        out (RegSelect),a
        xor a
        out (RegData),a
        out (RegData),a
        out (RegData),a
        out (RegData),a
        ret
CameraX equ 0c08fh
; ImpactProbe found water at the driver's centre. Preserve the point of
; impact while finding the nearest dry candidate for the return descent.
FindDryWaterLane:
        ld a,(CourseWater)
        or a
        jp z,ImpactCrashWater
        ld d,255             ; best lateral displacement
        ld e,0               ; column
FindDryCell:
        ld a,e
        add a,a
        add a,a
        add a,a
        add a,12
        cp 24
        jr c,TryNextCell
        cp 216
        jr nc,TryNextCell
        push af
        call ScreenWater
        jr z,DryCandidate
        pop af
        jr TryNextCell
DryCandidate:
        pop af
        ld c,a
        ld a,(PlayerX)
        sub c
        jr nc,CompareCell
        neg
CompareCell:
        cp d
        jr nc,TryNextCell
        ld d,a
        ld a,c
        ld (DryX),a
TryNextCell:
        inc e
        ld a,e
        cp 28
        jr c,FindDryCell
        ld a,d
        inc a
        jr z,WaterPenalty
        ld a,(DryX)
        ld (ImpactLastSafe),a    ; keep the splash at the point of impact
WaterPenalty:
        jp ImpactCrashWater
DryX equ 0c08eh
ScreenWater:
        push de
        ld e,a
        ld d,PlayerY
        call ImpactProbe
        pop de
        ld a,(ImpactMaterial)
        xor 9
        sub 1
        sbc a,a                 ; Z marks a dry surface
        ret

TrafficStep:
        ; The horizontal flag marks the last safe point to begin publishing
        ; after vertical retrace has started. Re-arm only before that retrace.
        in a,(066h)
        bit 0,a
        jr nz,TrafficFlagsReady
        ld a,2
        out (066h),a
TrafficFlagsReady:
        call EnemyStep
        call GrassPrepare
        ld hl,Cooldown
        ld a,(hl)
        or a
        jr z,CarsAddress
        dec (hl)
CarsAddress:
        ld ix,SatBuffer
        ld a,(PlayerBlast)
        or a
        jr z,PlayerControllable
        ld c,a
        ld a,PlayerArtBank
        ld (BankReg),a
        call DrawWreckScene
        jr PlayerReady
PlayerControllable:
        ld a,(ReturnFlash)
        or a
        jr z,PlayerVisible
        ld a,(Cooldown)
        or a
        jr nz,PlayerFlashTest
        ld (ReturnFlash),a
        jr PlayerVisible
PlayerFlashTest:
        ld a,(Frames)
        bit 1,a                   ; $7116: two frames visible, two hidden
        jr nz,PlayerReady
PlayerVisible:
        call DrawEquippedPlayer
PlayerReady:
        ; Reserve four high-priority sprites. A traffic impact later in this
        ; same tick can fill them before the SAT is published.
        push ix
        ld de,16
        add ix,de
        ld hl,CarList
        ld b,10
NextCar:
        ld a,(hl)
        or a
        jr nz,CarOccupied
        ld de,4                  ; empty record has no pose or collision state
        add hl,de
        jr CarDone
CarOccupied:
        ld e,a
        inc hl
        ld d,(hl)                ; biased screen top: 28 means row zero
        inc hl
        ld a,(hl)
        ld (CarPose),a
        inc hl
        ld a,(hl)
        ld (CarID),a
        inc hl
        ld a,d
        cp 212+60-GameShift
        jr c,VisibleCar
InactiveCar:
        jr CarDone
VisibleCar:
        sub 60-GameShift
        ld d,a
        ld a,(CarID)
        call ImpactCar
        jr c,InactiveCar
TestBullet:
        call ShotHitCar
        jr nc,TrafficSprite
        call ImpactShotCar
        ld a,(Hits)
        inc a
        cp 10
        jr c,CountHit
        ld a,9
CountHit:
        ld (Hits),a
        jr InactiveCar
TrafficSprite:
        ld a,(GrassCoverage)
        or a
        call nz,GrassRival
        call DrawBlue
CarDone:
        dec b
        jp nz,NextCar
        call PursuitStep
        call TruckStep
        call ShotDraw
        call PickDraw
        call CowsDraw
        call HelicopterStep
        call VolcanStep
        call TreesStep
        call FinishSpriteList
        pop ix
        jp ImpactDraw
FinishSpriteList:
        push ix
        pop hl
        ld de,SatBuffer
        or a
        sbc hl,de
        ; Effects and grass can take the live attribute list past 255 bytes.
        ; Hide unused entries up to the previous frame's actual end.
        ld de,(SatUsed)
        ld (SatUsed),hl
        ld (SatCount),hl
        ex de,hl
        or a
        sbc hl,de
        jr c,SatReady
        jr z,SatReady
        srl h
        rr l
        srl h
        rr l
        ld b,l
        push ix
        pop hl
        ld de,4
SatClearTail:
        ld (hl),216
        add hl,de
        djnz SatClearTail
        ld de,SatBuffer
        or a
        sbc hl,de
        ld (SatCount),hl
SatReady:
        ret

; In the arcade $3A20 stops the camera and race clock at the gate. The
; player keeps travelling relative to the stationary road for up to 64 ticks.
GateExitBegin:
        xor a
        ld (GateExitTravel),a
        ld (GrassCoverage),a
        ; The exit moves straight up and no longer runs DriveStep.
        ld (DriveShowHeading),a
        ld (DriveNextHeading),a
        ld (DriveSpin),a
        ld a,(DriveScrollFrac)
        ld (GateExitFrac),a
        call ScrollRoad
        call GateExitDraw
        jp DrawHud
GateExitStep:
        ld a,(Phase)
        cp 2
        ret nz                   ; the airport has its own moving camera
        ld a,(GateExitTravel)
        cp 216
        ret nc
        ld hl,(DriveSpeed)
        ld a,h
        cp 4
        jr nc,GateExitMove
        ld hl,0400h              ; a crawling finish still clears the road before the tally
GateExitMove:
        ld de,(GateExitFrac)     ; Q8.8: travel in D, fraction in E
        add hl,de
        ld (GateExitFrac),hl
        ld a,(DriveJumpPhase)
        or a
        call nz,DriveJumpTick    ; a jump already in progress keeps its poses and scale
GateExitDraw:
        xor a
        ld (HeliSatBytes),a
        ld ix,SatBuffer
        call DrawEquippedPlayer
        push ix
        pop de
        ld hl,SatBuffer
        ld a,(GateExitTravel)
        ld c,a
GateExitStrip:
        ld a,l
        cp e                    ; the player's equipment fits in the first 256 bytes
        jp z,FinishSpriteList
        ld a,(hl)
        sub c
        jr nc,GateExitStripY
        cp 240                  ; Y register 240..255 still has pixels on screen
        jr nc,GateExitStripY
        ld a,216                ; fully above the screen: suppress modulo-256 re-entry
GateExitStripY:
        ld (hl),a
        inc hl
        inc hl
        inc hl
        inc hl
        jr GateExitStrip

DrawBlue:
        ld a,(Stage)
        cp 2
        jp z,FreewayTrafficDraw
        push bc
        push hl
        ld a,(CarPose)
        and 038h
        rrca
        rrca
        ld l,a
        ld h,0
        push de
        ld de,RivalStyles
        add hl,de
        pop de
        ld b,(hl)
        inc hl
        ld c,(hl)
        ld a,(CarPose)
        and 7
        add a,a
        add a,a
        add a,c
        ld c,a
        ld a,b
        call EmitCarParts
        pop hl
        pop bc
        ret

; A = palette, C = first of four resident patterns. DE = top/inner-left.
; Used by both traffic and grass. IX advances one four-sprite metasprite.
EmitCarParts:
        ; Both 16-pixel strips have the same X. The HUD on plane B has
        ; priority over these sprites whenever either strip can overlap it.
        ld b,a
        ld a,d
        sub 172
        cp 44
        sbc a,a
        and 020h
        or b
        ld b,a
        ld a,e
        sub 8
        ld (ix+2),a
        ld (ix+10),a
        sbc a,a
        and 3
        or b
        ld (ix+3),a
        ld (ix+11),a
        ld a,e
        add a,8
        ld (ix+6),a
        ld (ix+14),a
        ld a,b
        adc a,0
        ld (ix+7),a
        ld (ix+15),a
        ld a,d
        dec a
        ld (ix+0),a
        ld (ix+4),a
        add a,16
        ld (ix+8),a
        ld (ix+12),a
        ld (ix+1),c
        inc c
        ld (ix+5),c
        inc c
        ld (ix+9),c
        inc c
        ld (ix+13),c
        ld de,16
        add ix,de
        ret
RivalStyles: db 040h,128,080h,176,0c0h,176,080h,208,0c0h,208
HudPhase equ 0c098h
SatUsed equ 0c099h
HudFull equ 0d198h
HudClockLast equ 0d199h          ; last rendered BCD minutes and seconds
HudClockWidth equ 0d19bh

; HUD glyph IDs match the small fixed font in the diagnostic.
WriteHud:
        ld hl,HudPhase
        ld a,(Phase)
        cp (hl)
        jp z,HudValues
        ld (hl),a
        or a
        jr nz,HudGamePhase
        ld a,(AudioStatus)
        or a
        ld hl,AudioLoadingText
        jr z,HudCopy
        dec a
        ld hl,TitleText
        jr z,HudCopy
        dec a
        ld hl,AudioAbsentText
        jr z,HudCopy
        ld hl,AudioSmallText
        jr HudCopy
HudGamePhase:
        cp 5
        ld hl,OpeningText
        jr z,HudCopy
        cp 6
        ld hl,LaunchText
        jr z,HudCopy
        dec a
        ld hl,RaceText
        jr z,HudCopy
        dec a
        jr nz,HudOtherPhase
        ld a,(Stage)
        or a
        ld hl,WinText
        jr z,HudCopy
        ld hl,ClearText
        jr HudCopy
HudOtherPhase:
        ld a,(Phase)
        sub 2
        dec a
        ld hl,TimeOutText
        jr z,HudCopy
        ld a,(TimeBonusCheat)
        or a
        ld hl,EndText
        jr z,HudCopy
        call PanelSelect
        ld hl,08024h             ; timed bonus HUD for the airport result
HudCopy:
        ld a,255
        ld (HudClockLast),a       ; force all clock digits when the layout changes
        ld a,1
        ld (HudFull),a
        ld (ScoreDirty),a
        ld de,HudBuffer
        ld b,32
Glyph:
        ld a,(hl)
        inc hl
        cp 32
        jr z,Blank
        cp 65
        jr c,Number
        sub 23
        jr StoreGlyph
Number:
        sub 16
        jr StoreGlyph
Blank:
        ld a,1
StoreGlyph:
        ld (de),a
        inc de
        xor a
        ld (de),a
        inc de
        djnz Glyph
HudValues:
        ld a,(Phase)
        or a
        ret z
        cp 2
        jr z,HudGateClock
        cp 4
        jr nz,HudRaceClock
        ld a,(TimeBonusCheat)
        or a
        ret z
        jr HudTimeBonus
HudGateClock:
        ld hl,HudBuffer+22
        call StageWriteTime
HudTimeBonus:
        ld hl,HudBuffer+50
        ld a,(StageBonusSecs)
        call StageHighDigit
        ld a,(StageBonusSecs)
        call StageDigit
        ld (hl),69
        inc hl
        inc hl
        ld a,(StageBonusCents)
        call StageHighDigit
        ld a,(StageBonusCents)
        call StageDigit
        ret
HudRaceClock:
        dec a
        ret nz
        ld hl,(StageMinutes)
        ld de,(HudClockLast)
        ld a,h
        xor d
        jr nz,HudClockSeconds
        ld a,l
        xor e
        ld a,4
        jr z,HudClockFraction
HudClockSeconds:
        ld (HudClockLast),hl
        ld a,l
        and 15
        or 32
        ld (HudBuffer+42),a
        ld a,68
        ld (HudBuffer+44),a
        ld a,h
        rrca
        rrca
        rrca
        rrca
        and 15
        or 32
        ld (HudBuffer+46),a
        ld a,h
        and 15
        or 32
        ld (HudBuffer+48),a
        ld a,69
        ld (HudBuffer+50),a
        ld a,(Stage)
        add a,33
        ld (HudBuffer+62),a
        ld a,14
HudClockFraction:
        ld (HudClockWidth),a
        ld hl,(StageTenths)
        ld a,l
        and 15
        or 32
        ld (HudBuffer+52),a
        ld a,h
        rrca
        rrca
        rrca
        rrca
        and 15
        or 32
        ld (HudBuffer+54),a
        ld a,(ScoreDirty)
        or a
        ret z
        ld (HudFull),a
        xor a
        ld (ScoreDirty),a
        ld de,ScoreTotal
        ld hl,HudBuffer+6
        call HudScoreDigits
        ld de,ScoreHigh
        ld hl,HudBuffer+26
HudScoreDigits:
        ld bc,0700h             ; $155C draws seven places and suppresses leading zeroes
HudScorePair:
        ld a,(de)
        bit 0,b
        jr z,HudScoreHighNibble
        inc de
        jr HudScoreNibble
HudScoreHighNibble:
        rrca
        rrca
        rrca
        rrca
HudScoreNibble:
        and 15
        jr nz,HudScoreVisible
        bit 0,c
        jr nz,HudScoreVisible
        ld a,b
        dec a
        ld a,1
        jr nz,HudScoreStore
        xor a
HudScoreVisible:
        ld c,1
        add a,32
HudScoreStore:
        ld (hl),a
        inc hl
        inc hl
        djnz HudScorePair
        ret
PublishHud:
        call ProgressPublish
        ld a,(HudFull)
        or a
        jr nz,PublishHudAll
        ld a,(Phase)
        cp 2
        jr z,PublishHudAll
        dec a
        ret nz
        ; End at the same clock tile every frame. Usually only its last
        ; two digits change. Minutes/seconds use the entire 14-byte range.
        ld a,(HudClockWidth)
        ld b,a
        ld c,Vram
        ld a,0b8h
        sub b
        ld l,a
        ld h,0ech
        ld a,7
        call SetAddress
        ld a,56
        sub b
        add a,HudBuffer & 255
        ld l,a
        ld h,HudBuffer/256
        otir
        ret
PublishHudAll:
        ld a,(Phase)
        cp 3
        call z,PublishGameOver
        xor a
        ld (HudFull),a
        ld a,7
        ld hl,0ec80h
        call SetAddress
        ld hl,HudBuffer
        ld bc,04060h
        jp UploadBlocks16
PublishGameOver:
        call HideSprites
        call PanelSelect
        jp 08012h
OpeningText: db "          ENTER TO SKIP         "
LaunchText:  db " START                          "
AudioAbsentText: db "OPL4 ABSENT       ENTER TO START"
AudioSmallText: db "OPL4 NEEDS 512K   ENTER TO START"
AudioLoadingText: db "          LOADING OPL4          "
TitleText: db "      PRESS ENTER TO START      "
RaceText:    db "1UP        HI                ST "
WinText:     db " QUALIFIED 0       BONUS 00 00  "
ClearText:   db " CLEARED           BONUS 00 00  "
TimeOutText: db "           TIME OVER            "

EndText:     db "   LAP CLEAR       NEXT ROUND   "

; Per-course graphics, collision, traffic and world coordinates from the board.
CourseTiles   equ 0c0a5h
CourseMap     equ CourseTiles+2
CoursePalette equ CourseMap+2
CourseOrder   equ CoursePalette+2
CourseRows    equ CourseOrder+1
CourseLength  equ CourseRows+1
CourseGround  equ CourseLength+2
CourseFace    equ CourseGround+1
CourseEnemy   equ CourseFace+1
CourseWater   equ CourseEnemy+1
CourseCamList equ CourseWater+1
CourseCamX    equ CourseCamList+2
CourseCacheOffset equ CourseCamX+2
CourseCacheBank equ CourseCacheOffset+2
CourseSize    equ CourseCacheBank+1-CourseTiles
RoadPatchBank equ CourseTiles+CourseSize
        assert RoadPatchBank < EndingBank
CourseDescriptors:
        dw Course1,Course2,Course3,Course4,Course5
Course1: dw RoadChunks,RoadMapChunks,PaletteData
        db RowOrderBank,RowDictBank
        dw RouteLength
        db GroundBank,FaceBank,Enemy1Bank,0
        dw CameraWindows1,256,RoadCachePtr-08000h
        db RoadCacheBank
Course2: dw Road2Chunks,RoadMap2Chunks,Palette2
        db RowOrder2Bank,RowDict2Bank
        dw RouteLength2
        db Ground2Bank,Face2Bank,Enemy2Bank,1
        dw CameraWindows2,0,RoadCache2Ptr-08000h
        db RoadCache2Bank
Course3: dw Road3Chunks,RoadMap3Chunks,Palette3
        db RowOrder3Bank,RowDict3Bank
        dw RouteLength3
        db Ground3Bank,Face3Bank,Enemy3Bank,1
        dw CameraWindows3,16384,RoadCache3Ptr-08000h
        db RoadCache3Bank
Course4: dw Road4Chunks,RoadMap4Chunks,Palette4
        db RowOrder4Bank,RowDict4Bank
        dw RouteLength4
        db Ground4Bank,Face4Bank,Enemy4Bank,1
        dw CameraWindows4,256,RoadCache4Ptr-08000h
        db RoadCache4Bank
Course5: dw Road5Chunks,RoadMap5Chunks,Palette5
        db RowOrder5Bank,RowDict5Bank
        dw RouteLength5
        db Ground5Bank,Face5Bank,Enemy5Bank,1
        dw CameraWindows5,256,RoadCache5Ptr-08000h
        db RoadCache5Bank
SetAddress:
        ld e,a
        xor a
        out (RegSelect),a
        ld a,l
        out (RegData),a
        ld a,h
        out (RegData),a
        ld a,e
        out (RegData),a
        ret
SelectPal:
        ld b,a
        ld a,13
        out (RegSelect),a
        ld a,b
        out (RegData),a
        ret
ScreenOff:
        ld b,0
        jr DisplayControl
ScreenOn:
        ld b,080h
DisplayControl:
        call WaitFreshBlank
        ld a,0c8h              ; R8, disable both read and write auto-increment
        out (RegSelect),a
        in a,(RegData)
        and 07fh
        or b
        out (RegData),a
        ret
; S#2 VR is live even while the display is off. An older vertical IRQ can
; still be latched after a long upload and does not guarantee palette timing.
WaitFreshBlank:
        in a,(065h)
        bit 6,a
        jr nz,WaitFreshBlank
WaitForRetrace:
        in a,(065h)
        bit 6,a
        jr z,WaitForRetrace
        ret
HideSprites:
        ld a,3
        ld hl,0fe00h
        call SetAddress
        ld b,125
HideLoop:
        ld a,216
        out (Vram),a
        xor a
        out (Vram),a
        out (Vram),a
        ld a,16
        out (Vram),a
        djnz HideLoop
        ret

UploadChunks:
        ld a,(hl)
        inc hl
        or a
        ret z
        ld (BankReg),a
        ld e,(hl)
        inc hl
        ld d,(hl)
        inc hl
        ld c,(hl)
        inc hl
        ld b,(hl)
        inc hl
        push hl
        ex de,hl
        ld a,b
        ld e,c                    ; each descriptor is 1..16384 bytes
        ld c,Vram
        or a
        jr z,CopyTail
CopyPages:
        ld b,0
        otir
        dec a
        jr nz,CopyPages
CopyTail:
        ld b,e
        inc b
        dec b
        jr z,CopyDone
        otir
CopyDone:
        pop hl
        jr UploadChunks
Registers:
        db 1,0,2,0,220,0,0,11,0,0,077h
        db 0,0,0,0,252,1,0,0,12,0,5,0
LoadUpperColors:
        call WaitFreshBlank
        ld a,14
        out (RegSelect),a
        ld a,128
        out (RegData),a
        ld bc,06061h
        otir
        ret
RivalColors: incbin "rival_colors.bin"
PaletteData: incbin "palette.bin"
Palette2: incbin "palette2.bin",0,48
Palette3: incbin "palette3.bin",0,48
Palette4: incbin "palette4.bin",0,48
Palette5: incbin "palette5.bin",0,48
        include "camera.inc"
        include "cows.inc"
        include "helicopter.inc"
        include "pursuit.inc"
        include "trucks.inc"
        include "volcan.inc"
        include "roadside.inc"
        include "drive.inc"
        include "shot.inc"
        include "pickup.inc"
        include "impact.inc"
        include "enemy.inc"
        include "stage.inc"
        include "ending.inc"
DrawArcadePlayer:
        ld a,(Stage)
        cp 2
        jp z,FreewayPlayerDraw
DrawPlayerRegular:
        ; The unmodified, straight chassis is permanently in patterns 0/1.
        ; Publish its two SAT entries without opening the actor bank.
        ld hl,(DriveNoseUp)      ; L = nose pose, H = skid state
        ld a,(DriveShowHeading)
        or h
        or l
        ld hl,DriveJumpPhase
        or (hl)
        jr nz,DrawPlayerPose
        ld a,(DriveJumpLimit)
        cp 72
        jr z,DrawPlayerPose
        xor a
        ld (JumpWanted),a
        push ix
        pop hl
        ld (hl),PlayerY-17
        inc hl
        ld (hl),a
        inc hl
        ld a,(PlayerX)
        ld (hl),a
        inc hl
        ld (hl),040h
        inc hl
        ld (hl),PlayerY-1
        inc hl
        ld (hl),1
        inc hl
        ld (hl),a
        inc hl
        ld (hl),040h
        inc hl
        push hl
        pop ix
        ret
DrawPlayerPose:
        ld a,PlayerArtBank
        ld (BankReg),a
        jp DrawChassis
        include "equipment_draw.inc"
        include "audio.inc"
        include "progress.inc"
        include "banks.inc"
        ds 08000h-$,0ffh
        incbin "banks.bin",0,(ActorLogicBank-1)*16384
        phase 08000h
        include "heli_logic.inc"
        include "heli_fall_draw.inc"
        include "pursuit_logic.inc"
        include "volcan_logic.inc"
        include "return_lane.inc"
        include "stage-begin.inc"
        include "tree_logic.inc"
        if RanchDecorCount
        include "ranch_decor.inc"
        endif
        include "truck_logic.inc"
        ds 0c000h-$,0ffh
        dephase
        phase 08000h
        include "jump_poses.inc"
        include "weapon_poses.inc"
StudioROM:
        dephase
        phase 0d600h                 ; temporary on cold boot, below the $f300 stack
        include "studio.inc"
StudioEnd:
        assert StudioEnd <= 0f000h   ; leave at least $300 bytes for the boot stack
        dephase
        phase StudioROM+StudioEnd-StudioOpening
PlayfieldROM:
        dephase
        phase 0d800h            ; studio scratch is free after its cold-boot ident
PlayfieldRAM:
        include "grass.inc"
        include "freeway.inc"
        include "freeway_player.inc"
        include "cow_scan.inc"
        include "cliffs.inc"
PlayfieldEnd:
        assert PlayfieldEnd <= 0e800h
        dephase
        phase PlayfieldROM+PlayfieldEnd-PlayfieldRAM
        include "freeway_player_poses.inc"
        ; Keep the player renderer's PC separate from actor entry points so
        ; the hardware debugger can trace either mapped bank during gameplay.
        ds 0bc00h-$,0ffh
        include "jump_draw.inc"
        include "equipment_poses.inc"
        ds 0c000h-$,0ffh
        dephase
        incbin "banks.bin",PlayerArtBank*16384
