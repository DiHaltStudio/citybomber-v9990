; MoonSound. Five concurrent VGM streams: music, FM effects/engine, PCM B,
; SCC effects mapped to two wave slots, player wreck. Mapper window belongs
; to audio only in Main between complete graphics operations, always under DI.
AudioBooted     equ 0d150h
AudioStatus     equ 0d151h      ; 1 ready, 2 OPL4 absent, 3 SRAM under 512 KiB
AudioOn         equ 0d100h
AudioParts      equ 0d101h
AudioQuantum    equ 0d102h
AudioTracks     equ 0d110h        ; bank, address, loop bank/address, wait, command
AudioStride     equ 9
AudioPending    equ 0d140h
AudioMotorTicks equ 0d145h
AudioGround     equ 0d146h        ; player material, independent of the rival probes
AudioSurfaceTicks equ 0d147h      ; original player +$56 shared by shield and terrain
AudioFlankState equ 0d149h
AudioTurnDir    equ 0d14ah
AudioTurnTicks  equ 0d14bh
AudioGameMix    equ 012h          ; L=2, R=2: 6 dB headroom on both FM and PCM

AudioInit:
        xor a
        ld hl,AudioOn
        ld de,AudioOn+1
        ld bc,AudioTurnTicks-AudioOn
        ld (hl),a
        ldir
        ld a,2
        ld (AudioStatus),a
        call AudioDetectOPL4
        ret nz
        ld de,0211h                 ; RAM headers, external memory access enabled
        call AudioWave
        ld a,3
        ld (AudioStatus),a
        call AudioCheckRAM
        ret nz
        ld de,0320h                 ; wave SRAM starts at $200000
        call AudioWave
        ld de,0400h
        call AudioWave
        ld de,0500h
        call AudioWave
        call AudioBus
        ld a,6
        out (07eh),a
        ld ix,AudioWavesChunks
AudioUploadBank:
        ld a,(ix+0)
        or a
        jr z,AudioUploaded
        ld (BankReg),a
        ld l,(ix+1)
        ld h,(ix+2)
        ld e,(ix+3)
        ld d,(ix+4)
        ; At 3.58 MHz OUTI/OTIR writes are at least 16 T-states apart.
        ; Wave memory port 06h takes 28 YMF278B clocks (under 1 microsecond).
        ld c,07fh
        ld a,d
        or a
        jr z,AudioUploadTail
AudioUploadPage:
        ld b,0
        otir
        dec a
        jr nz,AudioUploadPage
AudioUploadTail:
        ld b,e
        inc b
        dec b
        jr z,AudioUploadNext
        otir
AudioUploadNext:
        ld de,5
        add ix,de
        jr AudioUploadBank
AudioUploaded:
        ld de,0210h
        call AudioWave
        ld de,0f800h+AudioGameMix
        call AudioWave
        ld de,0f900h+AudioGameMix
        call AudioWave
        ld de,02cch                 ; ~4.16 ms per TIMER1 update
        call AudioFM
        ld de,0401h                 ; poll unmasked FT1, game owns interrupts
        call AudioFM
        ld a,1
        ld (AudioOn),a
        ld (AudioStatus),a
        ret

; Initial probe has a finite wait when an expansion is absent.
AudioCheckRAM:
        ; Detect aliasing of 128 KiB blocks before uploading. Each probe
        ; location belongs to the SRAM image and will be overwritten by it.
        ld b,0
AudioProbeWrite:
        call AudioProbeAddress
        ld d,6
        ld a,b
        add a,051h
        ld e,a
        call AudioWave
        inc b
        ld a,b
        cp 4
        jr nz,AudioProbeWrite
        ld b,0
AudioProbeRead:
        call AudioProbeAddress
        call AudioBus
        ld a,6
        out (07eh),a
        call AudioBus
        in a,(07fh)
        sub 051h
        cp b
        ret nz
        inc b
        ld a,b
        cp 4
        jr nz,AudioProbeRead
        ret
AudioProbeAddress:
        ld a,b
        add a,a
        add a,020h
        ld e,a
        ld d,3
        call AudioWave
        ld de,0400h
        call AudioWave
        ld de,0500h
        jp AudioWave

; Z when NEW2 enables a YMF278B and wave R#2 identifies the chip.
AudioDetectOPL4:
        in a,(0c4h)
        inc a
        jr z,AudioNoOPL4
        call AudioReady
        ret nz
        ld a,5
        out (0c6h),a
        call AudioReady
        ret nz
        ld a,3                      ; NEW2 enables the OPL4 wave ports
        out (0c7h),a
        call AudioReady
        ret nz
        ld a,2
        out (07eh),a
        call AudioReady
        ret nz
        in a,(07fh)
        and 0e0h
        cp 020h
        ret
AudioNoOPL4:
        inc a                       ; floating bus returned $ff: NZ = absent
        ret

AudioReady:
        ld b,0
AudioProbeWait:
        in a,(0c4h)
        and 3
        ret z
        djnz AudioProbeWait
        ret
AudioBus:
        in a,(0c4h)
        and 3                      ; BUSY or wave header load in progress
        jr nz,AudioBus
        ret
AudioWave:
        ld c,07eh
        jr AudioOut
AudioFM:
        ld c,0c4h
AudioOut:
        ; A new tone header can take ~300 us, so respect LD on wave writes.
        ld a,c
        cp 07eh
        jr nz,AudioOutReady
AudioHeaderWait:
        in a,(0c4h)
        and 2
        jr nz,AudioHeaderWait
AudioOutReady:
        out (c),d
AudioOutSelectWait:
        in a,(0c4h)
        rrca
        jr c,AudioOutSelectWait
        inc c
        out (c),e
        ret

; The game may enter from result, timeout or the previous lap. Stop all
; hardware gates as well as their streams before installing the next scene.
AudioTitle:
        ld a,(AudioOn)
        or a
        ret z
        xor a
        ld hl,AudioTracks
        ld de,AudioTracks+1
        ld bc,AudioTurnTicks-AudioTracks
        ld (hl),a
        ldir
        ld de,0b000h
AudioMuteFM:
        call AudioFM
        inc d
        ld a,d
        cp 0b9h
        jr nz,AudioMuteFM
        ld de,06800h
AudioMuteWave:
        call AudioWave
        inc d
        ld a,d
        cp 070h                    ; include the dedicated wreck voice at $6F
        jr nz,AudioMuteWave
        ret
; KEY OFF leaves release envelopes audible. Mute both stereo mixers during
; the VRAM upload, including a cut in the middle of the opening music.
AudioLoadSilence:
        call AudioTitle
        ld e,03fh               ; L=7, R=7: mute FM and wave output
AudioMixOutputs:
        ld a,(AudioOn)
        or a
        ret z
        ld d,0f8h
        call AudioWave
        inc d
        jp AudioWave
AudioStage:
        ld e,AudioGameMix       ; restore both mixers after the silent upload
        call AudioMixOutputs
        ld a,(Stage)
        ld e,a
        ld d,0
        ld hl,AudioStageMusic
        add hl,de
        ld a,(hl)
        jp AudioRequest
AudioStageMusic: db 052h,053h,050h,051h,055h

AudioGate:
        push af
        ld a,05ah
        jr AudioScene
AudioTimeUp:
        push af
        ld a,05bh
        jr AudioScene
AudioEnding:
        push af
        ld a,05eh
AudioScene:
        push bc
        push de
        push hl
        push af
        call AudioTitle
        pop af
        call AudioRequest
        pop hl
        pop de
        pop bc
        pop af
        ret

AudioHeliRotor:
        push af
        ld a,00dh                 ; logical $44 -> sound CPU $0D
        jr AudioEffect
AudioHeliFall:
        push af
        ld a,00ch                 ; $1812C: damaged rotor
        jr AudioEffect
AudioHeliImpact:
        push af
        ld a,036h                 ; $1816C: ground impact
        jr AudioEffect
AudioShieldWarning:
        push af
        ld a,07ah                 ; the two saws tick through their last six seconds
        jr AudioEffect
AudioEnemyShell:
        push af
        ld a,012h                 ; $272C, logical $1D -> one byte at $2593
        jr AudioEffect
AudioHeliBomb:
        push af
        ld a,079h                 ; logical $47 -> sound CPU $79
        jr AudioEffect
AudioCraterSpin:
        push af
        ld a,032h                 ; $266E -> logical $0A, sound CPU $32
        jr AudioEffect
AudioTreeHit:
        push af
        ld a,02ch                 ; $268C -> logical $0D, sound CPU $2C
        jr AudioEffect
AudioCowFlee:
        push af
        ld a,02ah
        jr AudioEffect
AudioCowHit:
        push af
        ld a,02bh
        jr AudioEffect
AudioShot:
        push af
        ld a,073h
        jr AudioEffect
AudioBazooka:
        push af
        ld a,030h
        jr AudioEffect
AudioExplosion:
        push af
        ld a,029h
        jr AudioEffect
AudioJump:
        push af
        ld a,02dh
        jr AudioEffect
AudioLand:
        push af
        ld a,02fh
        jr AudioEffect
AudioPickup:
        push af
        ld a,034h                ; $86EC, all four non-zero equipment masks
AudioEffect:
        push hl
        push de
        call AudioRequest
        pop de
        pop hl
        pop af
        ret

AudioTouch:
        push af
        ld a,028h
        jr AudioEffect
AudioFlank:
        ld a,(AudioFlankState)
        or a
        ret nz
        inc a
        ld (AudioFlankState),a
        push af
        ld a,026h
        jr AudioEffect
AudioBrake:
        push af
        ld a,033h
        jr AudioEffect
AudioWater:
        push af
        ld a,035h
        jr AudioEffect
AudioPlayerBurn:
        push af
        ld a,029h
        jr AudioEffect
AudioPlayerWreck:
        push af
        ld a,037h
        jr AudioEffect
AudioReturn:
        push af
        ld a,038h                ; $8D76 on the first frame of the descent
        jr AudioEffect
AudioTimeWarning:
        push af
        ld a,078h
        jr AudioEffect

; $83F4/$8468/$8534 check the previous material on entering a tile.
AudioTerrainStep:
        push af                  ; keep the collision class returned by ImpactProbe
        ld a,(ImpactMaterial)
        ld hl,AudioGround
        cp (hl)
        ld (hl),a
        jr z,AudioTerrainDone
        cp 3
        jr z,AudioRoughEntry
        cp 5
        jr z,AudioSlideEntry
        cp 7
        jr nz,AudioTerrainDone
        ld hl,(DriveSpeed)
        ld a,h
        or l
        jr z,AudioTerrainDone
AudioSlideEntry:
        ld a,009h
        jr AudioEffect
AudioRoughEntry:
        ld a,031h
        jr AudioEffect
AudioTerrainDone:
        pop af
        ret

AudioTallyPulse:                ; $1AD54 tests the global frame, every fourth roll tick
        push af
        ld a,(Frames)
        and 3
        cp 3
        jr nz,AudioTallyQuiet
        ld a,00fh
        jp AudioEffect
AudioTallyQuiet:
        pop af
        ret
AudioResultChime:               ; $1AE64 / $1AEA0 / $1B29A result transitions
        push af
        ld a,014h
        jp AudioEffect

; $6E58 increments steering buildup by $10 to $300, once per direction.
AudioTurn:
        ld hl,(DriveSpeed)
        ld a,h
        or l
        ret z
        ld a,(Keys)
        and 090h
        ld hl,AudioTurnDir
        jr z,AudioTurnReset
        cp (hl)
        jr nz,AudioTurnReset
        inc hl
        ld a,(hl)
        cp 49
        ret nc
        cp 48
        jr z,AudioTurnCap
        inc (hl)
        ld a,(hl)
        cp 48
        ret c
AudioTurnCap:
        ld a,(DriveMaxRate)
        ld hl,DriveSpeed+1
        cp (hl)
        ret nz
        ld hl,AudioTurnTicks
        inc (hl)
        ld a,031h
        jp AudioRequest
AudioTurnReset:
        ld (hl),a
        inc hl
        ld (hl),0
        ret

; $7154 chooses one sound path using last frame's terrain before probing again.
AudioMotor:
        call AudioTurn
        ld a,(DriveJumpPhase)
        or a
        ret nz
        ld a,(AudioGround)
        cp 3
        ret z
        cp 5
        jr z,AudioOnSlide
        cp 7
        jr z,AudioOnSlide
        cp 6
        jr z,AudioOnGrass
        ld a,(PickGear)
        bit 2,a
        jr z,AudioRoadMotor
        ld hl,AudioSurfaceTicks
        inc (hl)
        ld a,(hl)
        and 63
        ld (hl),a
        jr nz,AudioRoadMotor
        ld a,025h
        call AudioRequest
AudioRoadMotor:
        ld hl,AudioMotorTicks
        inc (hl)
        ld a,(hl)
        and 15
        ret nz
        ld a,(DriveSpeed+1)
        cp 9
        ret nc
        or a
        jp nz,AudioRequest
        inc a
        jr AudioRequest
AudioOnSlide:
        ld e,009h
        jr AudioSurfaceMotor
AudioOnGrass:
        ld e,017h
AudioSurfaceMotor:
        ld hl,(DriveSpeed)
        ld a,h
        or l
        ret z
        ld a,l
        add a,128
        ld a,h
        adc a,0
        cpl
        and 15
        ld hl,AudioSurfaceTicks
        cp (hl)
        jr c,AudioSurfacePulse
        inc (hl)
        ret
AudioSurfacePulse:
        ld (hl),0
        ld a,e
; Queue at most one command per original hardware voice. Table and queue are
; fixed memory; requests from gameplay never disturb the graphics mapper.
AudioRequest:
        ld e,a
        ld a,(AudioOn)
        or a
        ret z
        ld a,e
        ld hl,AudioPending
        cp 070h
        jr nc,AudioRequestSCC
        cp 050h
        jr nc,AudioRequestSave
        inc hl
        cp 020h
        jr c,AudioRequestSave
        inc hl
        cp 037h
        jr nz,AudioRequestSave
        inc hl
        inc hl
        jr AudioRequestSave
AudioRequestSCC:
        ld hl,AudioPending+3
AudioRequestSave:
        ld a,(hl)
        cp e
        ret nc
        ld (hl),e
        ret

; Service elapsed quarter-frames while waiting for VBlank. VBlank also settles
; any missed quanta after a heavy graphics frame, retaining the VGM tempo.
AudioPoll:
        ld a,(AudioParts)
        or a
        ret z
        in a,(0c4h)
        bit 6,a
        ret z
        ld hl,AudioParts
        dec (hl)
        ld de,0480h
        call AudioFM
        jr AudioTick
AudioFrame:
        ld a,(AudioOn)
        or a
        ret z
AudioFrameCatchup:
        ld hl,AudioParts
        ld a,(hl)
        or a
        jr z,AudioFrameBegin
        dec (hl)
        call AudioTick
        jr AudioFrameCatchup
AudioFrameBegin:
        ld (hl),3
        ld de,0480h
        call AudioFM
AudioTick:
        ld a,(AudioQuantum)
        inc a
        and 3
        ld (AudioQuantum),a
        ld a,184
        jr nz,AudioSetStep
        dec a                      ; 183+184+184+184 = 735 samples at 60 Hz
AudioSetStep:
        neg
        ld e,a
        ld d,0ffh                  ; DE = -183 or -184 samples, shared by all five lanes
        macro RunAudioLane lane
        ld a,(AudioPending+lane)
        or a
        jr z,.playing
        push de
        ld hl,AudioPending+lane
        ld ix,AudioTracks+lane*AudioStride
        call AudioInstall
        pop de
.playing:
        ld a,(AudioTracks+lane*AudioStride)
        or a
        jr z,.next
        ld hl,(AudioTracks+lane*AudioStride+6)
        add hl,de
        jr nc,.events              ; remaining samples < this quantum
        ld (AudioTracks+lane*AudioStride+6),hl
        jr .next
.events:
        push de
        ld ix,AudioTracks+lane*AudioStride
        call AudioVoice
        pop de
.next:
        endmacro
        RunAudioLane 0
        RunAudioLane 1
        RunAudioLane 2
        RunAudioLane 3
        RunAudioLane 4
        ret

AudioInstall:
        ld (hl),0
        ; During a longer PCM effect the original driver admits commands of
        ; equal/higher priority. Repeated cow contact retriggers the sample.
        cp 020h
        jr c,AudioAccept
        cp 040h
        jr nc,AudioAccept
        cp (ix+8)
        ret c
AudioAccept:
        ld (ix+8),a
        ld e,a
        ld d,0
        ld l,e
        ld h,d
        add hl,hl
        add hl,de
        add hl,hl
        ld a,AudioCuesBank
        ld (BankReg),a
        ld de,AudioCuesPtr
        add hl,de
        push ix
        pop de
        ld bc,6
        ldir
        xor a
        ld (ix+6),a
        ld (ix+7),a
        ret

AudioVoice:
        ex de,hl                   ; signed time deficit in DE
        ld l,(ix+1)
        ld h,(ix+2)
        ld a,(ix+0)
        ld (BankReg),a
AudioOpcode:
        ; Most instructions fit in one mapped bank. Only the last four
        ; bytes need per-byte checking when an instruction straddles $bfff.
        ld a,h
        cp 0bfh
        jr nz,AudioFast
        ld a,l
        cp 0fch
        jr nc,AudioBoundary
AudioFast:
        ld a,(hl)
        inc hl
        cp 0d0h
        jr z,AudioRegisterFast
        cp 061h
        jr z,AudioDelayFast
        jr AudioEndOpcode
AudioBoundary:
        call AudioByte
        cp 0d0h
        jr z,AudioRegister
        cp 061h
        jr z,AudioDelay
AudioEndOpcode:
        ; End (66h). Loop descriptors address an opcode in the bank window.
        ld a,(ix+3)
        ld (ix+0),a
        or a
        jr z,AudioEnded
        ld (BankReg),a
        ld l,(ix+4)
        ld h,(ix+5)
        jr AudioOpcode
AudioEnded:
        ld (ix+8),a
        ret
AudioRegisterFast:
        ld a,(hl)
        inc hl
        cp 2
        jr z,AudioFastWave
        add a,a                     ; FM ports C4/C5 or C6/C7
        add a,0c4h
        ld c,a
        jr AudioFastPort
AudioFastWave:
        ld c,07eh
AudioFastHeader:
        in a,(0c4h)
        and 2
        jr nz,AudioFastHeader
AudioFastPort:
        outi                        ; select and write directly from VGM
AudioFastSelectWait:
        in a,(0c4h)
        rrca
        jr c,AudioFastSelectWait
        inc c                       ; DE retains the stream's time deficit
        outi
        jr AudioOpcode
AudioDelayFast:
        ld c,(hl)
        inc hl
        ld b,(hl)
        inc hl
        jr AudioApplyDelay
AudioRegister:
        push de
        call AudioByte
        or a
        ld c,0c4h
        jr z,AudioRegisterPort
        dec a
        ld c,0c6h
        jr z,AudioRegisterPort
        ld c,07eh
AudioRegisterPort:
        call AudioByte
        ld d,a
        call AudioByte
        ld e,a
        call AudioOut
        pop de
        jr AudioOpcode
AudioDelay:
        call AudioByte
        ld c,a
        call AudioByte
        ld b,a
AudioApplyDelay:
        push hl
        ld h,b
        ld l,c
        add hl,de
        ex de,hl
        pop hl
        jp nc,AudioOpcode           ; wait was shorter than elapsed time
        ld (ix+1),l
        ld (ix+2),h
        ex de,hl
        ld (ix+6),l
        ld (ix+7),h
        ret

AudioByte:
        ld a,(hl)
        inc hl
        bit 6,h
        ret z
        ld h,080h
        push af
        ld a,(ix+0)
        inc a
        ld (ix+0),a
        ld (BankReg),a
        pop af
        ret
