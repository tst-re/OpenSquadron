/**
 * @file snd_synth.c
 * @brief Per tick-block synth update: snd_SynthTick_591484 and the voice /
 *        ramp pass snd_UpdateVoicesAndRamps_5914B1.
 *
 * Once per tick block, snd_SynthTick_591484 stores the block duration in the
 * VM fixed time unit (1/256 ms) and runs snd_UpdateVoicesAndRamps_5914B1,
 * which for every voice: steps the SoundMacro VM, advances the two
 * controller LFOs and the vibrato LFO, runs the two pitch sweeps, applies
 * the sustain (CC route 5) and portamento (CC route 6) switches, kicks /
 * stops the mixer channel, fades pan and volume, computes the pitch
 * (portamento glide, pitch wheel, vibrato, sweeps, CC pitch scale) and the
 * volume (volume ramps x voice volume x CC routes), pushes both to the
 * channel, then steps the 32 volume ramps.
 *
 * Address cluster 0x591484..0x59257B.
 *
 * Original source file: snd.c (binary).
 */

#include "snd/snd_mixer.h"
#include "snd/snd_songpage.h"
#include "snd/snd_vm.h"

#include "snd_internal.h"

int snd_TicksPerBuffer_7CCBCC;

uint8_t snd_VoiceCcOverride_7CEC00[64]; /* binary: unsigned __int8[64], 0x7CEC00..0x7CEC40 */

char snd_Muted_7D1660;

snd_CcRamps snd_CcRamps_7D7E80[32];

int snd_MixFrequency_7DE90C;

void snd_SynthTick_591484(void) {
    if (snd_TicksPerBuffer_7CCBCC) {
        snd_PortamentoStep_6E14C8 = 8 * (32000 * snd_TicksPerBuffer_7CCBCC / snd_MixFrequency_7DE90C);
        snd_UpdateVoicesAndRamps_5914B1();
    }
}

void snd_UpdateVoicesAndRamps_5914B1(void) {
    int k;
    int rampIdx;

    for (k = 0; k < snd_MaxChannels_7DA3A0; ++k) {
        snd_Voice *vox = &snd_Voices_7D1F80[k];
        unsigned int pitch;
        unsigned int pitchSwept;
        int pitchWheel = 0;
        int doPitchBend;
        int vol;
        int pan;
        int aux1;
        int aux2;
        uint8_t kgId;
        int lfoIdx;
        int sweepIdx;

        if (vox->programBase) {
            snd_VmStep_59257C(vox);
        }
        if (vox->streamSlotInUse) {
            continue;
        }

        /* LFO 0/1: the 32-bit phase wraps; LUT index ((phase % period) << 4) / (period >> 8). */
        for (lfoIdx = 0; lfoIdx < 2; ++lfoIdx) {
            snd_VoiceLfo *lfo = &(&vox->lfo0)[lfoIdx];
            if (lfo->period) {
                lfo->phase += (unsigned int)snd_PortamentoStep_6E14C8;
                lfo->output = snd_LfoLut_58B9DB((int)(16 * (lfo->phase % lfo->period) /
                                                      (lfo->period >> 8)));
            }
        }

        /* Vibrato LFO: no period != 0 guard; the output is stored as 32 bits. */
        if (vox->flags & 0x2000) {
            vox->mod.vibratoLfo.phase =
                (int)((unsigned int)vox->mod.vibratoLfo.phase + (unsigned int)snd_PortamentoStep_6E14C8);
            vox->mod.vibratoLfo.output = snd_LfoLut_58B9DB(
                (int)(16 *
                      ((unsigned int)vox->mod.vibratoLfo.phase % (unsigned int)vox->mod.vibratoLfo.period) /
                      ((unsigned int)vox->mod.vibratoLfo.period >> 8)));
        }

        /* Pitch sweep 1/2: countdown 0 -> reload from the step count and clear the sweep. */
        for (sweepIdx = 0; sweepIdx < 2; ++sweepIdx) {
            if (vox->pitchSweepTimes[sweepIdx]) {
                if (--vox->fade.pitchSweepCountdown[sweepIdx]) {
                    vox->pitchSweep[sweepIdx] = (int)((unsigned int)vox->pitchSweep[sweepIdx] +
                                                      (unsigned int)vox->mod.pitchSweepAdd[sweepIdx]);
                } else {
                    vox->fade.pitchSweepCountdown[sweepIdx] = vox->pitchSweepTimes[sweepIdx];
                    vox->pitchSweep[sweepIdx] = 0;
                }
            }
        }

        /* 0x4000000 = sustain pedal held: CC route 5 (CC 0x40) > 0x1F80. */
        if (vox->keygroupId == 255) {
            vox->flags &= ~0x4000000u;
        } else if (snd_VoiceGetCcRoute5_58C6B1(vox) > 0x1F80u) {
            vox->flags |= 0x4000000u;
        } else {
            vox->flags &= ~0x4000000u;
        }

        /* 0x800 = portamento on: CC route 6 (CC 0x41) > 0x1F80, unless the
         * macro fixed the state (0x1000) or the voice is playing (0x10). */
        if ((vox->flags & 0x1000) == 0 && (vox->flags & 0x10) == 0 && vox->keygroupId != 255) {
            if (snd_VoiceGetCcRoute6_58C6CD(vox) > 0x1F80u) {
                if ((vox->flags & 0x800) == 0) {
                    snd_VmPortamentoEnable_591314(vox);
                }
                vox->flags |= 0x800u;
            } else {
                vox->flags &= ~0x800u;
                snd_KeygroupSetVoiceState_58BC36(vox->keygroupId, vox->keygroupVariant, 0);
            }
        }

        /* 0x20 kick pending -> 0x10 playing, start the mixer channel. */
        if (vox->flags & 0x20) {
            vox->flags &= ~0x20u;
            vox->flags |= 0x10u;
            snd_ChanIface_KickVoice_598621((uint8_t)k);
        }
        /* 0x80 stop pending, deferred while sustained; LOBYTE(flags) &= 0x6F. */
        if ((vox->flags & 0x80) && (vox->flags & 0x4000000) == 0) {
            vox->flags = (vox->flags & ~0xFFu) | (vox->flags & 0x6Fu);
            snd_ChanIface_StopVoice_598636((uint8_t)k);
        }
        if (vox->flags & 0x40000) {
            vox->flags &= ~0x40000u;
            snd_null_598649((uint8_t)k);
        }

        /* age is unsigned and wraps (no clamp). */
        if (vox->age) {
            vox->age -= (unsigned int)snd_PortamentoStep_6E14C8 * vox->ageCountSpeed;
        }

        /* Pan fade: target - (time >> 8) * slope, clamp 0..0x7F0000; ends at time == 0. */
        if (vox->flags & 0x8000) {
            vox->pan = (int)((unsigned int)vox->fade.panFadeTarget -
                             (unsigned int)vox->panFadeSlope * (vox->fade.panFadeTime >> 8));
            if (vox->pan < 0) {
                vox->pan = 0;
            }
            if ((unsigned int)vox->pan > 0x7F0000u) {
                vox->pan = 8323072;
            }
            vox->fade.panFadeTime -= (unsigned int)snd_PortamentoStep_6E14C8;
            if (!vox->fade.panFadeTime) {
                vox->flags &= ~0x8000u;
                vox->pan = vox->fade.panFadeTarget;
            }
        }

        /* Pitch: portamento glide, then the pitch wheel. 0x20010 reads the
         * live wheel (CC route 2, cached at fade.cachedPitchWheel); otherwise
         * the cached value is used. */
        pitch = (unsigned int)snd_LerpPitchPortamento_58DFE8(vox);
        if (vox->flags & 0x20010) {
            if (vox->keygroupId != 255) {
                uint16_t pitchWheelRaw = snd_VoiceGetCcRoute2_58C65D(vox);
                pitchWheel = pitchWheelRaw;
                vox->fade.cachedPitchWheel = pitchWheelRaw;
                doPitchBend = 1;
            } else {
                doPitchBend = 0;
            }
        } else {
            pitchWheel = vox->fade.cachedPitchWheel;
            doPitchBend = 1;
        }
        if (doPitchBend && pitchWheel != 0x2000) {
            int wheelDelta = pitchWheel - 0x2000;
            int bentPitch;
            unsigned int pCurr;
            unsigned int pNext;
            if (wheelDelta >= 0) {
                int bendUpScaled = vox->pitchWheelRange[1] * wheelDelta;
                snd_PitchBendUp_598C23((uint16_t)(bendUpScaled >> 7), &pCurr, &pNext,
                                       (uint16_t)(pitch >> 16));
                bentPitch = (int)((((unsigned int)(bendUpScaled & 0x7F) * (pNext - pCurr)) >> 7) + pCurr);
            } else {
                int bendDownScaled = vox->pitchWheelRange[0] * -wheelDelta;
                snd_PitchBendDown_598C7E((uint16_t)(bendDownScaled >> 7), &pCurr, &pNext,
                                         (uint16_t)(pitch >> 16));
                bentPitch = (int)(pCurr - (((unsigned int)(bendDownScaled & 0x7F) * (pCurr - pNext)) >> 7));
            }
            if (bentPitch >= 0) {
                pitch = ((unsigned int)bentPitch <= 0xFFFF) ? ((unsigned int)bentPitch << 16) : 0xFFFF0000u;
            } else {
                pitch = 0;
            }
        }

        /* Vibrato: offset towards the pitch vibratoSemitones (+ cents) away,
         * scaled by the LFO output and the depth (mod wheel or 64). */
        if (vox->flags & 0x2000) {
            int vibOffset;
            int modScale;
            int vibPitchInt;
            int hiPitch = (int)(pitch >> 16);
            if (vox->mod.vibratoLfo.output >= 0) {
                int vibTargetUp =
                    (uint16_t)snd_PitchTransposeUp_598BE9((uint16_t)hiPitch, vox->mod.vibratoSemitones);
                if (vox->mod.vibratoCents) {
                    vibTargetUp += vox->mod.vibratoCents *
                                   ((int)(uint16_t)snd_PitchSemitoneUp_598BBB((uint16_t)vibTargetUp) - vibTargetUp) /
                                   100;
                }
                vibOffset = ((vibTargetUp - hiPitch) * vox->mod.vibratoLfo.output) >> 12;
            } else {
                int vibTargetDown =
                    (uint16_t)snd_PitchTransposeDown_598C06((uint16_t)hiPitch, vox->mod.vibratoSemitones);
                if (vox->mod.vibratoCents) {
                    vibTargetDown -=
                        (vibTargetDown - (int)(uint16_t)snd_PitchSemitoneDown_598BD2((uint16_t)vibTargetDown)) *
                        vox->mod.vibratoCents / 100;
                }
                vibOffset = ((hiPitch - vibTargetDown) * vox->mod.vibratoLfo.output) >> 12;
            }
            if ((vox->flags & 0x4000) == 0 || vox->keygroupId == 255) {
                modScale = 64;
            } else {
                modScale = (int)snd_VoiceGetCcRoute4_58C695(vox) >> 7;
            }
            vibPitchInt = modScale * (vibOffset >> 6) + hiPitch;
            if (vibPitchInt <= 0x7FFF) {
                if (vibPitchInt < 0) {
                    pitch = 0;
                } else {
                    pitch += (unsigned int)modScale * ((unsigned int)vibOffset << 10);
                }
            } else {
                pitch = 2147418112u; /* 0x7FFF0000 */
            }
        }

        /* Sweeps, then the CC route 3 rate scale (0x2000 = 1.0). */
        pitchSwept = (unsigned int)vox->pitchSweep[1] + (unsigned int)vox->pitchSweep[0] + pitch;
        if (vox->keygroupId == 255) {
            snd_ChanIface_SetPitch_598654((uint8_t)k, (uint16_t)(pitchSwept >> 16));
        } else {
            unsigned int pitchScaled =
                ((unsigned int)snd_VoiceGetCcRoute3_58C679(vox) * (pitchSwept >> 16)) >> 13;
            snd_ChanIface_SetPitch_598654((uint8_t)k, (uint16_t)pitchScaled);
        }

        /* Volume fade: as the pan fade, but ends at time <= 0 (signed). */
        if (vox->flags & 0x10000) {
            vox->volume = (unsigned int)vox->mod.volFadeTarget -
                          (unsigned int)vox->mod.volFadeSlope * ((unsigned int)vox->fade.volFadeTime >> 8);
            if (vox->volume & 0x80000000u) {
                vox->volume = 0;
            }
            if ((int)vox->volume > 8323072) {
                vox->volume = 8323072;
            }
            vox->fade.volFadeTime -= snd_PortamentoStep_6E14C8;
            if (vox->fade.volFadeTime <= 0) {
                vox->flags &= ~0x10000u;
                vox->volume = (unsigned int)vox->mod.volFadeTarget;
            }
        }

        /* Volume: (vol >> 7) x aux, x group, x master (0x15 music, 0x16 streamFlag). */
        pan = vox->pan;
        kgId = vox->keygroupId;
        vol = (snd_CcRamps_7D7E80[(vox->streamFlag != 0) + 21].currentValue >> 16) *
              (((snd_CcRamps_7D7E80[vox->volumeGroup].currentValue >> 16) *
                (((snd_CcRamps_7D7E80[vox->volumeGroup].auxCurrent >> 16) * ((int)vox->volume >> 7)) >> 7)) >>
               7);
        if (vox->voiceCcOverrideIdx != 255) {
            vol = snd_VoiceCcOverride_7CEC00[vox->voiceCcOverrideIdx] * (vol >> 7);
        }
        if (kgId == 255) {
            aux1 = 0;
        } else {
            vol = ((int)snd_VoiceGetCcRouteRoot_58C316(vox) >> 7) * (vol >> 7);
            if (pan != 0x800000) {
                uint16_t panRouteRaw = snd_VoiceGetCcRoute0_58C625(vox);
                pan += (int)((unsigned int)(((int)panRouteRaw >> 7) - 64) << 16);
                if (pan >= 0) {
                    pan = (pan <= 8323072) ? pan : 8323072;
                } else {
                    pan = 0;
                }
            }
            aux1 = snd_VoiceGetCcRoute1_58C641(vox) << 9;
            if (aux1 > 8323072) {
                aux1 = 8323072;
            }
        }
        /* Mono output: centre pan, no aux send 1. */
        if (snd_Muted_7D1660) {
            pan = 0x400000;
            aux1 = 0;
        }
        if (kgId == 255) {
            aux2 = 0;
        } else {
            aux2 = (vol * ((int)snd_VoiceGetCcRoute7_58C6E9(vox) >> 7)) >> 7;
            if (aux2 > 8323072) {
                aux2 = 8323072;
            }
        }
        vox->outputVolume = (uint16_t)(vol >> 8);
        snd_ChanIface_SetVolume_59866F((uint8_t)k, (unsigned int)vol, (unsigned int)pan, aux1, aux2);
    }

    for (rampIdx = 0; rampIdx < 32; ++rampIdx) {
        snd_CcRamps *ramp = &snd_CcRamps_7D7E80[rampIdx];
        if (ramp->stepCounter) {
            ramp->currentValue = (int)((unsigned int)ramp->targetValue -
                                       (unsigned int)ramp->slope * (unsigned int)(ramp->stepCounter >> 8));
            if (ramp->currentValue < 0) {
                ramp->currentValue = 0;
            }
            ramp->stepCounter -= snd_PortamentoStep_6E14C8;
            if (ramp->stepCounter <= 0) {
                uint8_t callbackType;
                ramp->currentValue = ramp->targetValue;
                ramp->stepCounter = 0;
                callbackType = ramp->callbackType;
                switch (callbackType) {
                case 1:
                    snd_SongPageStop_594981(ramp->pageHandle);
                    break;
                case 2:
                    snd_PagePause_594746(ramp->pageHandle);
                    break;
                case 3:
                    snd_PageSetTrackMute_594C66(ramp->pageHandle, 0, 0);
                    break;
                default:
                    break;
                }
            }
        }
        if (ramp->auxStep) {
            ramp->auxCurrent = (int)((unsigned int)ramp->auxTarget -
                                     (unsigned int)ramp->auxSlope * (unsigned int)(ramp->auxStep >> 8));
            if (ramp->auxCurrent < 0) {
                ramp->auxCurrent = 0;
            }
            ramp->auxStep -= snd_PortamentoStep_6E14C8;
            if (ramp->auxStep <= 0) {
                ramp->auxCurrent = ramp->auxTarget;
                ramp->auxStep = 0;
            }
        }
    }
}
