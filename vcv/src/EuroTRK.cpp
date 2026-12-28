#include "plugin.hpp"
#include <osdialog.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
extern "C" {
#include "../../firmware/src/tracker.c"
}
static struct EuroTRK16* g_vcv_inst = nullptr;
static bool g_vcv_help = false, g_vcv_rec = false, g_vcv_perf = false;
static int g_vcv_thm = 0, g_vcv_hpage = 0, g_vcv_bank = 0, g_vcv_chain = 0, g_vcv_bsel = 1, g_vcv_csel = 0;
static char g_vcv_msg[96] = "";
static bool vcvLoadTrkBuffer(const uint8_t* b, size_t n) {
    if (!b || n < 16) return false;
    bool ok = trk_deserialize_song(b, (uint32_t)n) != 0;
    if (!ok && b[0] == 'T' && b[1] == 'R' && b[2] == 'K') {
        trk_midi_panic();
        trk_song_file_t* dst = g_trk.active_slot ? &g_trk.slot_b : &g_trk.slot_a;
        std::memset(dst, 0, sizeof(trk_song_file_t));
        std::memcpy(dst, b, std::min(n, sizeof(trk_song_file_t)));
        ok = true;
    }
    if (ok) {
        g_trk.sel_pattern = 0; g_trk.sel_track = 0; g_trk.sel_step = 0;
        for (int sl = 0; sl < 2; sl++) {
            trk_song_file_t* sf = sl ? &g_trk.slot_b : &g_trk.slot_a;
            sf->active_tracks = 16;
            for (int pt = 0; pt < (int)TRK_PATTERNS_MAX; pt++)
                for (int i = 0; i < 16; i++) sf->patterns[pt].tracks[i].midi_ch = i;
        }
    }
    return ok;
}
static bool g_vcv_ext_midi_clk = false;
static void vcv_midi_tx(uint8_t st, uint8_t d1, uint8_t d2);
static void vcv_midi_rt(uint8_t msg);
struct EuroTRK16 : Module {
    enum ParamId { PLAY_PARAM, STOP_PARAM, REC_PARAM, PAT_PARAM, SLOT_PARAM, GROOVE_PARAM, MUTE_PARAM, SOLO_PARAM, GEN_PARAM, COPY_PARAM, PASTE_PARAM, UNDO_PARAM, BANK_PARAM, ORDER_PARAM, CLEAR_PARAM, BPM_PARAM, CVPOL_PARAM, PRESET_PARAM, SAVE_PARAM, LOAD_PARAM, MANUAL_PARAM, CLKDIV_PARAM, OCTDN_PARAM, OCTUP_PARAM, TIE_PARAM, PROB_PARAM, TRSPUP_PARAM, TRSPDN_PARAM, DIR_PARAM, RATCH_PARAM, COND_PARAM, LEN_PARAM, SCALE_PARAM, TRKTYP_PARAM, SLIDE_PARAM, THEME_PARAM, TURING_PARAM, CHORD_PARAM, ARP_PARAM, LFO_PARAM, OCTV_PARAM, REV_PARAM, INV_PARAM, ROT_PARAM, FILL_PARAM, ACC_PARAM, GATEP_PARAM, HUM_PARAM, CCMOD_PARAM, PFILL_PARAM, STEP_ARP_PARAM, CV_CURVE_PARAM, TRK_GROOVE_PARAM, RR_VOICE_PARAM, ORD_SCENE_PARAM, RHY_PRESET_PARAM, PARAMS_LEN };
    enum InputId { CLK_INPUT, RST_INPUT, REC_VOCT_INPUT, REC_GATE_INPUT, CV_TUR_INPUT, CV_PRB_INPUT, CV_TRP_INPUT, CV_PAT_INPUT, INPUTS_LEN };
    enum OutputId { VOCT_OUTPUT, GATE_OUTPUT, CVMOD_OUTPUT, CLK_OUTPUT, ENUMS(MONO_VOCT, 16), ENUMS(MONO_GATE, 16), ENUMS(MONO_CVMOD, 16), OUTPUTS_LEN };
    enum LightId { PLAY_LIGHT, REC_LIGHT, SLOT_A_LIGHT, SLOT_B_LIGHT, GRP_BLUE, GRP_GRN, GRP_YEL, GRP_RED, LIGHTS_LEN };
    float voct[16] = {}, gate[16] = {}, cvmod[16] = {};
    midi::Output midiOut;
    uint8_t presetIdx = 0, grooveIdx = 0, genIdx = 0;
    dsp::SchmittTrigger tPlay, tStop, tRec, tPat, tSlot, tGrv, tMute, tSolo, tGen, tCopy, tPaste, tUndo, tBank, tOrd, tClr, tPol, tPre, tSave, tLoad, tMan, tClkDiv, tOctDn, tOctUp, tTie, tProb, tTrspUp, tTrspDn, tDir, tRatch, tCond, tLen, tScale, tTrkTyp, tSlide, tTheme, tTuring, tChord, tArp, tLfo, tOctv, tRev, tInv, tRot, tFill, tAcc, tGateP, tHum, tCcMod, tPFill, tStepArp, tCvCrv, tTrkGrv, tRrVc, tOrdSc, tRhyPr, tClk, tRst, tRecGt;
    dsp::PulseGenerator clkPulse;
    uint32_t msAcc = 0, msNow = 0, uiDiv = 0;
    EuroTRKExpMsg expLeft[2], expRight[2];
    uint8_t expAccMask = 0u;
    int8_t expLastTrp = 0;
    uint8_t expLastScene = 0xFFu;
    bool expFillPrev = false;
    EuroTRK16() {
        config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
        configButton(PLAY_PARAM, "Play"); configButton(STOP_PARAM, "Stop"); configButton(REC_PARAM, "Step Record");
        configButton(PAT_PARAM, "Pattern P1/P2"); configButton(SLOT_PARAM, "RAM Slot A/B"); configButton(GROOVE_PARAM, "Velocity Groove");
        configButton(MUTE_PARAM, "Mute Track"); configButton(SOLO_PARAM, "Solo Track"); configButton(GEN_PARAM, "Generate (Euclid/Arp/LFO)");
        configButton(COPY_PARAM, "Copy Track"); configButton(PASTE_PARAM, "Paste Track"); configButton(UNDO_PARAM, "Undo");
        configButton(BANK_PARAM, "Song Bank (B01-B16)"); configButton(ORDER_PARAM, "Song Order Editor"); configButton(CLEAR_PARAM, "Clear Step");
        configParam(BPM_PARAM, 40.f, 240.f, 120.f, "BPM"); configButton(CVPOL_PARAM, "Track Pitch Follow (OFF / T01-T04)"); configButton(PRESET_PARAM, "Genre Preset");
        configButton(SAVE_PARAM, "MIDI & CV Panic (All Notes Off)"); configButton(LOAD_PARAM, "Bar-Synced Pattern Queue (Next Pattern)"); configButton(MANUAL_PARAM, "Live Pattern Reload (Restore Snapshot)");
        configButton(CLKDIV_PARAM, "Track Clock Divider"); configButton(OCTDN_PARAM, "Octave Down"); configButton(OCTUP_PARAM, "Octave Up");
        configButton(TIE_PARAM, "Insert Tie / Legato ==="); configButton(PROB_PARAM, "Step Probability (100/75/50/25%)");
        configButton(TRSPUP_PARAM, "Transpose Track +1"); configButton(TRSPDN_PARAM, "Transpose Track -1");
        configButton(DIR_PARAM, "Track Direction (FWD/REV/PING/RND)"); configButton(RATCH_PARAM, "Step Ratchet (1x-4x)");
        configButton(COND_PARAM, "Step Trigger Condition"); configButton(LEN_PARAM, "Track Length (16/12/8/7/5/4)");
        configButton(SCALE_PARAM, "Track Scale Quantize"); configButton(TRKTYP_PARAM, "Track Type (NOTE/TRIG/CLK/CVMOD)");
        configButton(SLIDE_PARAM, "Step Slide / Glide"); configButton(THEME_PARAM, "Live Pattern Snapshot (Save State)");
        configButton(TURING_PARAM, "Turing Machine Lock (OFF / 25% / 50% / 75% / 100%)"); configButton(CHORD_PARAM, "Polyphonic Chord Engine (OFF / MAJ / MIN / SUS4 / 7TH / OCT)"); configButton(ARP_PARAM, "Smart Scale Arpeggiator"); configButton(LFO_PARAM, "Auto-LFO on 14-bit CVMOD"); configButton(OCTV_PARAM, "Octavize Alternating Steps"); configButton(REV_PARAM, "Reverse Track Pattern"); configButton(INV_PARAM, "Invert Track Melody"); configButton(ROT_PARAM, "Rotate Pattern +1 Step"); configButton(FILL_PARAM, "Fill Pattern Steps");
        configButton(ACC_PARAM, "Step Velocity Accent (ACC!)"); configButton(GATEP_PARAM, "Step Gate Length (25% / 50% / 75% / 100%)"); configButton(HUM_PARAM, "Track Micro-Timing Humanize"); configButton(CCMOD_PARAM, "Step 14-Bit CVMOD Level (0-127)"); configButton(PFILL_PARAM, "Toggle Live Performance FILL State"); configButton(STEP_ARP_PARAM, "FT2 Step Arpeggio 0xy"); configButton(CV_CURVE_PARAM, "NerdSEQ CVMOD Curve"); configButton(TRK_GROOVE_PARAM, "Per-Track Groove & Swing"); configButton(RR_VOICE_PARAM, "Polyphonic Round-Robin Voices (OFF/2/3/4)"); configButton(ORD_SCENE_PARAM, "Order List Mute Scene (OFF/S1-S8)"); configButton(RHY_PRESET_PARAM, "Clave & Filter Rhythm Presets");
        configInput(CLK_INPUT, "External 24 PPQN Clock"); configInput(RST_INPUT, "Reset");
        configInput(REC_VOCT_INPUT, "Step Record 1V/Oct In"); configInput(REC_GATE_INPUT, "Step Record Gate In"); configInput(CV_TUR_INPUT, "CV Mod: Turing Lock (0-10V)"); configInput(CV_PRB_INPUT, "CV Mod: Step Probability (0-10V)"); configInput(CV_TRP_INPUT, "CV Mod: Track Transpose (+/-5V)"); configInput(CV_PAT_INPUT, "CV Mod: Pattern Select P01-P16 (0-10V)");
        configOutput(VOCT_OUTPUT, "Polyphonic 1V/Oct (16 ch)"); configOutput(GATE_OUTPUT, "Polyphonic Gate (16 ch)");
        configOutput(CVMOD_OUTPUT, "Polyphonic 14-bit CVMOD (16 ch)"); configOutput(CLK_OUTPUT, "Clock Out");
        for (int c = 0; c < 16; c++) { configOutput(MONO_VOCT + c, string::f("Track %d 1V/Oct", c + 1)); configOutput(MONO_GATE + c, string::f("Track %d Gate", c + 1)); configOutput(MONO_CVMOD + c, string::f("Track %d CVMOD", c + 1)); }
        g_vcv_inst = this; g_trk_midi_tx_cb = vcv_midi_tx; g_trk_midi_rt_cb = vcv_midi_rt; trk_init(); trk_tool_preset(0u); for(int i=0;i<16;i++){ g_trk.slot_a.patterns[0].tracks[i].midi_ch=i; g_trk.slot_a.patterns[1].tracks[i].midi_ch=i; } g_trk.slot_a.active_tracks=16;
        leftExpander.producerMessage = &expLeft[0]; leftExpander.consumerMessage = &expLeft[1];
        rightExpander.producerMessage = &expRight[0]; rightExpander.consumerMessage = &expRight[1];
    }
    void onMidi(uint8_t st, uint8_t d1, uint8_t d2) {
        uint8_t cmd = st & 0xF0u, ch = st & 0x0Fu;
        if (cmd == 0x90u && d2 > 0u) { voct[ch] = ((float)d1 - 60.f) / 12.f; gate[ch] = 10.f; if (ch < 8u && d2 >= 120u) expAccMask |= (uint8_t)(1u << ch); }
        else if (cmd == 0x80u || (cmd == 0x90u && d2 == 0u)) gate[ch] = 0.f;
        else if (cmd == 0xE0u) { uint16_t v14 = (uint16_t)(d1 & 0x7Fu) | ((uint16_t)(d2 & 0x7Fu) << 7); cvmod[ch] = ((float)v14 - 8192.f) / 8192.f * 5.f; }
        if (midiOut.deviceId >= 0) {
            midi::Message m;
            if (cmd == 0xD0u) { m.setSize(2); m.bytes[0] = st; m.bytes[1] = d1 & 0x7Fu; }
            else { m.setSize(3); m.bytes[0] = st; m.bytes[1] = d1 & 0x7Fu; m.bytes[2] = d2 & 0x7Fu; }
            midiOut.sendMessage(m);
        }
    }
    void process(const ProcessArgs& args) override {
        g_vcv_inst = this; trk_song_file_t* s = g_trk.active_slot ? &g_trk.slot_b : &g_trk.slot_a; uint8_t tr = g_trk.sel_track & 15u, stp = g_trk.sel_step & 127u;
        if (tPlay.process(params[PLAY_PARAM].getValue())) { trk_play(); std::strcpy(g_vcv_msg, "Playing"); }
        if (tStop.process(params[STOP_PARAM].getValue())) { trk_stop(msNow); std::memset(gate, 0, sizeof(gate)); std::strcpy(g_vcv_msg, "Stopped"); }
        if (tRec.process(params[REC_PARAM].getValue())) { g_vcv_rec = !g_vcv_rec; std::strcpy(g_vcv_msg, g_vcv_rec ? "STEP REC ON (Keys or REC V/O+GT)" : "Step Rec Off"); }
        if (tPat.process(params[PAT_PARAM].getValue())) { if (g_trk.playing) trk_queue_pattern(g_trk.sel_pattern ^ 1u); else g_trk.sel_pattern = (g_trk.sel_pattern + 1u) % TRK_PATTERNS_MAX; std::snprintf(g_vcv_msg, 80, "Pattern P%u", (g_trk.sel_pattern % TRK_PATTERNS_MAX) + 1); }
        if (tSlot.process(params[SLOT_PARAM].getValue())) { trk_switch_slot(g_trk.active_slot ^ 1u); std::snprintf(g_vcv_msg, 80, "RAM Slot %c", g_trk.active_slot ? 'B' : 'A'); }
        if (tGrv.process(params[GROOVE_PARAM].getValue())) { static const char* GN[4]={"4/4 Off-Beat","3/4 Waltz","Tri LFO","Poly-5"}; trk_tool_vel_groove(grooveIdx); std::snprintf(g_vcv_msg, 80, "Groove T%02u: %s", tr+1, GN[grooveIdx]); grooveIdx = (grooveIdx + 1u) & 3u; }
        if (tMute.process(params[MUTE_PARAM].getValue())) { trk_track_t* tt = &s->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX].tracks[tr]; tt->mute ^= 1u; std::snprintf(g_vcv_msg, 80, "Track %02u %s", tr+1, tt->mute ? "MUTED" : "UNMUTED"); }
        if (tSolo.process(params[SOLO_PARAM].getValue())) { trk_pattern_t* pt = &s->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX]; bool anyM = false; for (int i=0;i<16;i++) if (i!=tr && pt->tracks[i].mute) anyM=true; for (int i=0;i<16;i++) pt->tracks[i].mute = anyM ? 0u : (i==tr ? 0u : 1u); std::snprintf(g_vcv_msg, 80, "Track %02u %s", tr+1, anyM ? "SOLO OFF" : "SOLO"); }
        if (tGen.process(params[GEN_PARAM].getValue())) { if (genIdx == 0) { trk_tool_euclidean(5u, 16u, 0u); std::strcpy(g_vcv_msg, "Gen: Euclidean 5/16"); } else if (genIdx == 1) { trk_tool_arp(0u); std::strcpy(g_vcv_msg, "Gen: Smart Arpeggiator"); } else { trk_tool_auto_lfo(0u); std::strcpy(g_vcv_msg, "Gen: Auto-LFO CVMOD"); } genIdx = (genIdx + 1u) % 3u; }
        if (tCopy.process(params[COPY_PARAM].getValue())) { trk_copy_track(); std::snprintf(g_vcv_msg, 80, "Copied Track %02u", tr+1); }
        if (tPaste.process(params[PASTE_PARAM].getValue())) { trk_paste_track(); std::snprintf(g_vcv_msg, 80, "Pasted Track %02u", tr+1); }
        if (tUndo.process(params[UNDO_PARAM].getValue())) { trk_tool_undo(); std::strcpy(g_vcv_msg, "Undo"); }
        if (tBank.process(params[BANK_PARAM].getValue())) { g_vcv_bank ^= 1; g_vcv_chain = 0; g_vcv_help = false; }
        if (tOrd.process(params[ORDER_PARAM].getValue())) { g_vcv_chain ^= 1; g_vcv_bank = 0; g_vcv_help = false; }
        if (tClr.process(params[CLEAR_PARAM].getValue())) { trk_step_t* st = &s->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX].tracks[tr].steps[stp]; st->active = 0; st->tie = 0; trk_step_cursor(1); std::strcpy(g_vcv_msg, "Cleared Step"); }
        if (tPol.process(params[CVPOL_PARAM].getValue())) { trk_track_t* tt = &s->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX].tracks[tr]; uint8_t pf = (tt->pitch_follow + 1u) % 5u; trk_tool_pitch_follow(pf); std::snprintf(g_vcv_msg, 80, pf ? "T%02u Pitch Follow: T%02u" : "T%02u Pitch Follow: OFF", tr+1u, pf); }
        if (tPre.process(params[PRESET_PARAM].getValue())) { presetIdx = (presetIdx + 1u) & 3u; static const char* PR[4]={"Techno","Amen Break","IDM","Bassline"}; trk_tool_preset(presetIdx); for(int i=0;i<16;i++){ s->patterns[0].tracks[i].midi_ch=i; s->patterns[1].tracks[i].midi_ch=i; } s->active_tracks=16; std::snprintf(g_vcv_msg, 80, "Preset: %s", PR[presetIdx]); }
        if (tMan.process(params[MANUAL_PARAM].getValue())) { trk_pattern_reload(); std::strcpy(g_vcv_msg, "Live Pattern Reloaded!"); }
        if (tClkDiv.process(params[CLKDIV_PARAM].getValue())) { uint8_t d = trk_step_clk_div(s->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX].tracks[tr].clk_div, 1); s->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX].tracks[tr].clk_div = d; if (d > 128u) std::snprintf(g_vcv_msg, 80, "Trk %02u ClkDiv: %ux (Fast)", tr + 1u, d - 128u); else std::snprintf(g_vcv_msg, 80, "Trk %02u ClkDiv: /%u", tr + 1u, d); }
        if (tOctDn.process(params[OCTDN_PARAM].getValue())) { if (g_trk.octave > -2) g_trk.octave--; std::snprintf(g_vcv_msg, 80, "Octave: %d", g_trk.octave); }
        if (tOctUp.process(params[OCTUP_PARAM].getValue())) { if (g_trk.octave < 3) g_trk.octave++; std::snprintf(g_vcv_msg, 80, "Octave: %d", g_trk.octave); }
        if (tTie.process(params[TIE_PARAM].getValue())) { trk_step_t* st = &s->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX].tracks[tr].steps[stp]; st->active = 0; st->tie = 1; trk_step_cursor(1); std::strcpy(g_vcv_msg, "Inserted Tie ==="); }
        if (tProb.process(params[PROB_PARAM].getValue())) { trk_step_t* st = &s->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX].tracks[tr].steps[stp]; uint8_t np = (st->prob_2pct > 38u) ? 38u : (st->prob_2pct > 25u ? 25u : (st->prob_2pct > 13u ? 13u : 50u)); st->prob_2pct = np; std::snprintf(g_vcv_msg, 80, "Step Prob: %u%%", np * 2u); }
        if (tTrspUp.process(params[TRSPUP_PARAM].getValue())) { trk_tool_transpose(1); std::snprintf(g_vcv_msg, 80, "Transposed T%02u +1", tr + 1u); }
        if (tTrspDn.process(params[TRSPDN_PARAM].getValue())) { trk_tool_transpose(-1); std::snprintf(g_vcv_msg, 80, "Transposed T%02u -1", tr + 1u); }
        if (tDir.process(params[DIR_PARAM].getValue())) { trk_track_t* tt = &s->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX].tracks[tr]; tt->play_dir = (tt->play_dir + 1u) & 3u; static const char* DN[4]={"FWD","REV","PING-PONG","RANDOM"}; std::snprintf(g_vcv_msg, 80, "T%02u Dir: %s", tr+1u, DN[tt->play_dir]); }
        if (tRatch.process(params[RATCH_PARAM].getValue())) { trk_step_t* st = &s->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX].tracks[tr].steps[stp]; st->ratchet = (st->ratchet + 1u) & 3u; std::snprintf(g_vcv_msg, 80, "Step Ratchet: %ux", st->ratchet + 1u); }
        if (tCond.process(params[COND_PARAM].getValue())) { trk_step_t* st = &s->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX].tracks[tr].steps[stp]; st->cond = (st->cond + 1u) % TRK_COND_COUNT; static const char* CN[11]={"ALWAYS","1:2","2:2","1:4","4:4","1ST","!1ST","FILL","!FILL","PRE","!PRE"}; std::snprintf(g_vcv_msg, 80, "Step Cond: %s", CN[st->cond % 11u]); }
        if (tLen.process(params[LEN_PARAM].getValue())) { trk_track_t* tt = &s->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX].tracks[tr]; static const uint8_t LN[6]={16,12,8,7,5,4}; int ni=0; for(int i=0;i<6;i++) if(LN[i]==tt->length) ni=(i+1)%6; tt->length = LN[ni]; std::snprintf(g_vcv_msg, 80, "T%02u Length: %u steps", tr+1u, tt->length); }
        if (tScale.process(params[SCALE_PARAM].getValue())) { trk_track_t* tt = &s->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX].tracks[tr]; tt->scale = (tt->scale + 1u) % TRK_SCALE_COUNT; static const char* SN[7]={"CHROMATIC","MAJOR","MINOR","PENTATONIC","DORIAN","MIXOLYDIAN","PHRYGIAN"}; std::snprintf(g_vcv_msg, 80, "T%02u Scale: %s", tr+1u, SN[tt->scale % 7u]); }
        if (tTrkTyp.process(params[TRKTYP_PARAM].getValue())) { trk_track_t* tt = &s->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX].tracks[tr]; tt->type = (tt->type + 1u) & 3u; static const char* TN[4]={"NOTE","TRIG","CLK","CVMOD"}; std::snprintf(g_vcv_msg, 80, "T%02u Mode: %s", tr+1u, TN[tt->type]); }
        if (tSlide.process(params[SLIDE_PARAM].getValue())) { trk_step_t* st = &s->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX].tracks[tr].steps[stp]; st->glide ^= 1u; std::snprintf(g_vcv_msg, 80, "Step Glide: %s", st->glide ? "ON" : "OFF"); }
        if (tTheme.process(params[THEME_PARAM].getValue())) { trk_pattern_snapshot(); std::strcpy(g_vcv_msg, "Pattern Snapshot Saved!"); }
        if (tTuring.process(params[TURING_PARAM].getValue())) { trk_track_t* tt = &s->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX].tracks[tr]; static const uint8_t TL[5]={0,25,50,75,100}; int i=0; while(i<5 && TL[i]!=tt->turing_lock) i++; uint8_t nl=TL[(i+1)%5]; trk_tool_turing(nl); std::snprintf(g_vcv_msg,80,"T%02u Turing: %u%%%s",tr+1u,nl,nl==100?" (LOCK)":(nl?" (MUT)":" (OFF)")); }
        if (tChord.process(params[CHORD_PARAM].getValue())) { trk_track_t* tt = &s->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX].tracks[tr]; uint8_t nc=(tt->chord_mode+1)%6; trk_tool_chord_mode(nc); static const char* CM[6]={"OFF","MAJ","MIN","SUS4","7TH","OCT"}; std::snprintf(g_vcv_msg,80,"T%02u Chord: %s",tr+1u,CM[nc]); }
        if (tArp.process(params[ARP_PARAM].getValue())) { static uint8_t ap=0; ap=(ap%4)+1; trk_tool_arp(ap); std::snprintf(g_vcv_msg,80,"T%02u Smart Arp #%u",tr+1u,ap); }
        if (tLfo.process(params[LFO_PARAM].getValue())) { static uint8_t ls=0; ls=(ls+1)%4; trk_tool_auto_lfo(ls); static const char* LN[4]={"OFF","SINE","TRI","SAW"}; std::snprintf(g_vcv_msg,80,"T%02u CVMOD LFO: %s",tr+1u,LN[ls]); }
        if (tOctv.process(params[OCTV_PARAM].getValue())) { trk_tool_octavize(1); std::snprintf(g_vcv_msg,80,"T%02u Octavized",tr+1u); }
        if (tRev.process(params[REV_PARAM].getValue())) { trk_tool_reverse(); std::snprintf(g_vcv_msg,80,"T%02u Reversed",tr+1u); }
        if (tInv.process(params[INV_PARAM].getValue())) { trk_tool_invert(); std::snprintf(g_vcv_msg,80,"T%02u Inverted",tr+1u); }
        if (tRot.process(params[ROT_PARAM].getValue())) { trk_tool_rotate(1); std::snprintf(g_vcv_msg,80,"T%02u Rotated +1",tr+1u); }
        if (tFill.process(params[FILL_PARAM].getValue())) { trk_tool_fill(2, 60); std::snprintf(g_vcv_msg,80,"T%02u Fill Applied",tr+1u); }
        if (tAcc.process(params[ACC_PARAM].getValue())) { trk_step_t* st = &s->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX].tracks[tr].steps[stp]; uint8_t na = st->accent ? 0u : 1u; trk_tool_accent((uint8_t)stp, na); std::snprintf(g_vcv_msg,80,"Step Accent: %s",na?"ON (ACC!)":"OFF"); }
        if (tGateP.process(params[GATEP_PARAM].getValue())) { static uint8_t gi=0; static const uint8_t GP[4]={25,50,75,100}; gi=(gi+1)&3u; trk_tool_gate((uint8_t)stp, GP[gi]); std::snprintf(g_vcv_msg,80,"Step Gate: %u%%",GP[gi]); }
        if (tHum.process(params[HUM_PARAM].getValue())) { static uint8_t hi=0; static const uint8_t HM[4]={0,20,45,75}; hi=(hi+1)&3u; trk_tool_humanize(HM[hi]); std::snprintf(g_vcv_msg,80,"Track %02u Humanize: %u%%",tr+1u,HM[hi]); }
        if (tCcMod.process(params[CCMOD_PARAM].getValue())) { static uint8_t ci=0; static const uint8_t CV[5]={0,32,64,96,127}; ci=(ci+1)%5; trk_tool_cc_mod((uint8_t)stp, CV[ci]); std::snprintf(g_vcv_msg,80,"Step CVMOD: %u/127",CV[ci]); }
        if (tPFill.process(params[PFILL_PARAM].getValue())) { g_trk.momentary_fill ^= 1u; std::snprintf(g_vcv_msg,80,"Performance FILL: %s",g_trk.momentary_fill?"ACTIVE":"OFF"); }
        if (tStepArp.process(params[STEP_ARP_PARAM].getValue())) { trk_track_t* tt=&s->patterns[g_trk.sel_pattern%TRK_PATTERNS_MAX].tracks[tr]; tt->arp_xy=(tt->arp_xy+1u)&7u; static const char* AN[8]={"OFF","037 Min","047 Maj","037A m7","047B M7","057 Sus4","07C Oct5","0CC Oct"}; std::snprintf(g_vcv_msg,80,"T%02u FT2 Arp 0xy: %s",tr+1u,AN[tt->arp_xy]); }
        if (tCvCrv.process(params[CV_CURVE_PARAM].getValue())) { trk_track_t* tt=&s->patterns[g_trk.sel_pattern%TRK_PATTERNS_MAX].tracks[tr]; tt->cv_curve=(tt->cv_curve+1u)&3u; static const char* CN[4]={"STEP/HOLD","LIN RAMP","EXP PLUCK","LOG SWELL"}; std::snprintf(g_vcv_msg,80,"T%02u CVMOD Curve: %s",tr+1u,CN[tt->cv_curve]); }
        if (tTrkGrv.process(params[TRK_GROOVE_PARAM].getValue())) { trk_track_t* tt=&s->patterns[g_trk.sel_pattern%TRK_PATTERNS_MAX].tracks[tr]; tt->trk_groove=(tt->trk_groove+1u)%5u; static const char* GN[5]={"GLOBAL","50% STR","58% SWG","66% HVY","72% MPC"}; std::snprintf(g_vcv_msg,80,"T%02u Groove: %s",tr+1u,GN[tt->trk_groove]); }
        if (tRrVc.process(params[RR_VOICE_PARAM].getValue())) { trk_track_t* tt=&s->patterns[g_trk.sel_pattern%TRK_PATTERNS_MAX].tracks[tr]; tt->rr_voices=(tt->rr_voices+1u)&3u; static const char* RN[4]={"OFF (Mono)","2-Voice RR","3-Voice RR","4-Voice RR"}; std::snprintf(g_vcv_msg,80,"T%02u Poly RR: %s",tr+1u,RN[tt->rr_voices]); }
        if (tRhyPr.process(params[RHY_PRESET_PARAM].getValue())) { static uint8_t ri=0; const char* rn=trk_tool_rhythm_preset(ri); ri=(ri+1u)&3u; std::snprintf(g_vcv_msg,80,"T%02u Rhythm: %s",tr+1u,rn); }
        if (tOrdSc.process(params[ORD_SCENE_PARAM].getValue())) { uint8_t cp=g_trk.chain_pos%TRK_CHAIN_MAX; if(s->chain_len==0u)s->chain_len=1u; uint8_t rep=s->chain[cp].repeats&0x0Fu; if(rep==0u)rep=1u; uint8_t sc=((s->chain[cp].repeats>>4)+1u)%9u; s->chain[cp].repeats=(uint8_t)(rep|(sc<<4)); std::snprintf(g_vcv_msg,80,"Order #%u Mute Scene: %s",cp+1u,sc?string::f("S%u",sc).c_str():"OFF"); }
        if (tSave.process(params[SAVE_PARAM].getValue())) { trk_midi_panic(); for(int i=0;i<16;i++){ gate[i]=0.f; } std::strcpy(g_vcv_msg, "MIDI & CV PANIC (All Notes Off)"); }
        if (tLoad.process(params[LOAD_PARAM].getValue())) { uint8_t nx = (uint8_t)((g_trk.sel_pattern + 1u) % TRK_PATTERNS_MAX); trk_queue_pattern(nx); std::snprintf(g_vcv_msg, 80, "Queued Pattern P%02u (Bar Sync)", nx + 1u); }
        if (g_vcv_rec && inputs[REC_GATE_INPUT].isConnected() && tRecGt.process(inputs[REC_GATE_INPUT].getVoltage())) { int nn = (int)std::round(inputs[REC_VOCT_INPUT].getVoltage() * 12.f + 60.f); if (nn < 0) nn = 0; if (nn > 127) nn = 127; trk_step_t* st = &s->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX].tracks[tr].steps[stp]; st->active = 1; st->tie = 0; st->note = (uint8_t)nn; st->prob_2pct = 50u; trk_step_cursor(1); }
        if (tRst.process(inputs[RST_INPUT].getVoltage())) { trk_stop(msNow); trk_play(); }
        if (inputs[CLK_INPUT].isConnected()) {
            g_trk.ext_clk_active = 1u;
            if (tClk.process(inputs[CLK_INPUT].getVoltage())) trk_midi_rx_realtime(0xF8u, msNow);
        } else {
            if (!g_vcv_ext_midi_clk) g_trk.ext_clk_active = 0u;
            s->bpm = (uint16_t)params[BPM_PARAM].getValue();
        }
        uint32_t sr = (uint32_t)(args.sampleRate > 1000.f ? args.sampleRate : 44100.f);
        msAcc += 1000u; if (msAcc >= sr) { msNow += msAcc / sr; msAcc %= sr; }
        if (inputs[CV_TUR_INPUT].isConnected()) { float v=clamp(inputs[CV_TUR_INPUT].getVoltage()/10.f,0.f,1.f); s->patterns[g_trk.sel_pattern%TRK_PATTERNS_MAX].tracks[tr].turing_lock=(uint8_t)(v*100.f); }
        if (inputs[CV_PRB_INPUT].isConnected()) { uint8_t p2=(uint8_t)(clamp(inputs[CV_PRB_INPUT].getVoltage()/10.f,0.f,1.f)*50.f); trk_track_t* tt=&s->patterns[g_trk.sel_pattern%TRK_PATTERNS_MAX].tracks[tr]; for(uint32_t i=0;i<TRK_MAX_STEPS;i++) if(tt->steps[i].active) tt->steps[i].prob_2pct=p2; }
        if (inputs[CV_PAT_INPUT].isConnected()) { uint8_t np=(uint8_t)(clamp(inputs[CV_PAT_INPUT].getVoltage()/10.f,0.f,0.999f)*16.f); if(np!=(g_trk.sel_pattern%TRK_PATTERNS_MAX)) g_trk.sel_pattern=np; }
        if (inputs[CV_TRP_INPUT].isConnected()) { static int8_t lastTr=0; int8_t nt=(int8_t)std::round(clamp(inputs[CV_TRP_INPUT].getVoltage(),-5.f,5.f)*4.8f); if(nt!=lastTr){ trk_tool_transpose(nt-lastTr); lastTr=nt; } }
        EuroTRKExpMsg* em = nullptr;
        if (rightExpander.module && rightExpander.module->model && rightExpander.module->model->slug == "EuroTRKExp" && rightExpander.consumerMessage)
            em = (EuroTRKExpMsg*)rightExpander.consumerMessage;
        else if (leftExpander.module && leftExpander.module->model && leftExpander.module->model->slug == "EuroTRKExp" && leftExpander.consumerMessage)
            em = (EuroTRKExpMsg*)leftExpander.consumerMessage;
        if (em) {
            if (em->patConnected && (em->patSelect % TRK_PATTERNS_MAX) != (g_trk.sel_pattern % TRK_PATTERNS_MAX))
                g_trk.sel_pattern = em->patSelect % TRK_PATTERNS_MAX;
            if (em->trpConnected && em->transposeSt != expLastTrp) {
                trk_tool_transpose((int8_t)(em->transposeSt - expLastTrp));
                expLastTrp = em->transposeSt;
            } else if (!em->trpConnected) expLastTrp = 0;
            if (em->fillActive) { g_trk.momentary_fill = 1u; expFillPrev = true; }
            else if (expFillPrev) { g_trk.momentary_fill = 0u; expFillPrev = false; }
            if (em->sceneConnected && em->sceneSelect != expLastScene) {
                trk_mute_scene_load(em->sceneSelect & 7u);
                expLastScene = em->sceneSelect;
            } else if (!em->sceneConnected) expLastScene = 0xFFu;
        }
        trk_tick(1u, sr);
        float clkV = clkPulse.process(args.sampleTime) ? 10.f : 0.f;
        outputs[CLK_OUTPUT].setVoltage(clkV);
        static bool prevClkHigh = false;
        bool clkEdge = (clkV > 5.f && !prevClkHigh);
        prevClkHigh = (clkV > 5.f);
        auto sendToExp = [&](EuroTRKExpMsg* dst) { dst->linked = true; dst->playing = (g_trk.playing != 0u); dst->masterClk = clkEdge; dst->accentMask = expAccMask; };
        if (rightExpander.module && rightExpander.module->model && rightExpander.module->model->slug == "EuroTRKExp" && rightExpander.producerMessage) { sendToExp((EuroTRKExpMsg*)rightExpander.producerMessage); rightExpander.messageFlipRequested = true; }
        if (leftExpander.module && leftExpander.module->model && leftExpander.module->model->slug == "EuroTRKExp" && leftExpander.producerMessage) { sendToExp((EuroTRKExpMsg*)leftExpander.producerMessage); leftExpander.messageFlipRequested = true; }
        expAccMask = 0u;
        if ((++uiDiv & 7u) != 0u) return;
        outputs[VOCT_OUTPUT].setChannels(16); outputs[GATE_OUTPUT].setChannels(16); outputs[CVMOD_OUTPUT].setChannels(16);
        for (int c = 0; c < 16; c++) { outputs[VOCT_OUTPUT].setVoltage(voct[c], c); outputs[GATE_OUTPUT].setVoltage(gate[c], c); outputs[CVMOD_OUTPUT].setVoltage(cvmod[c], c); outputs[MONO_VOCT + c].setVoltage(voct[c]); outputs[MONO_GATE + c].setVoltage(gate[c]); outputs[MONO_CVMOD + c].setVoltage(cvmod[c]); }
        lights[PLAY_LIGHT].setBrightness(g_trk.playing ? 1.f : 0.f); lights[REC_LIGHT].setBrightness(g_vcv_rec ? 1.f : 0.f); lights[SLOT_A_LIGHT].setBrightness(g_trk.active_slot == 0 ? 1.f : 0.f); lights[SLOT_B_LIGHT].setBrightness(g_trk.active_slot == 1 ? 1.f : 0.f);
        lights[GRP_BLUE].setBrightness(0.0f); lights[GRP_GRN].setBrightness(0.0f); lights[GRP_YEL].setBrightness(0.0f); lights[GRP_RED].setBrightness(0.0f);
    }
    json_t* dataToJson() override {
        json_t* root = json_object();
        json_object_set_new(root, "midiOut", midiOut.toJson());
        static uint8_t b[sizeof(trk_song_file_t) + 64];
        uint32_t l = trk_serialize_song(b, sizeof(b));
        if (l > 0) json_object_set_new(root, "songHex", json_string(string::toBase64(b, l).c_str()));
        return root;
    }
    void dataFromJson(json_t* root) override {
        json_t* jm = json_object_get(root, "midiOut");
        if (jm) midiOut.fromJson(jm);
        json_t* j = json_object_get(root, "songHex");
        if (j && json_is_string(j)) {
            std::vector<uint8_t> d = string::fromBase64(json_string_value(j));
            if (!d.empty()) { trk_deserialize_song(d.data(), (uint32_t)d.size()); for (int sl = 0; sl < 2; sl++) { trk_song_file_t* sf = sl ? &g_trk.slot_b : &g_trk.slot_a; sf->active_tracks = 16; for (int pt = 0; pt < (int)TRK_PATTERNS_MAX; pt++) for (int i = 0; i < 16; i++) sf->patterns[pt].tracks[i].midi_ch = i; } }
        }
    }
};
static void vcv_midi_tx(uint8_t st, uint8_t d1, uint8_t d2) { if (g_vcv_inst) g_vcv_inst->onMidi(st, d1, d2); }
static void vcv_midi_rt(uint8_t msg) { if (g_vcv_inst) { if (msg == 0xF8u) g_vcv_inst->clkPulse.trigger(1e-3f); if (g_vcv_inst->midiOut.deviceId >= 0) { midi::Message m; m.setSize(1); m.bytes[0] = msg; g_vcv_inst->midiOut.sendMessage(m); } } }
struct EuroTRKDisplay : TransparentWidget {
    EuroTRK16* mod; bool focused = false;
    EuroTRKDisplay(EuroTRK16* m) : mod(m) {}
    void txt(NVGcontext* vg, float xm, float ym, float sz, NVGcolor col, int al, const char* s) {
        Vec p = mm2px(Vec(xm, ym)); nvgFontSize(vg, sz); nvgFillColor(vg, col); nvgTextAlign(vg, al); nvgText(vg, p.x, p.y, s, nullptr);
    }
    void onButton(const ButtonEvent& e) override {
        if (e.action == GLFW_PRESS && e.button == GLFW_MOUSE_BUTTON_LEFT) {
            float xm = e.pos.x / mm2px(Vec(1.f, 1.f)).x, ym = e.pos.y / mm2px(Vec(1.f, 1.f)).y;
            if (xm >= 5.5f && xm <= 119.5f && ym >= 7.f && ym <= 121.5f) {
                focused = true;
                if (g_vcv_help) { g_vcv_hpage = (g_vcv_hpage + 1) % 9; e.consume(this); return; }
                int tOff = ((g_trk.sel_track & 15u) >= 8) ? 8 : 0;
                int col = (int)((xm - 13.2f) / 12.6f);
                if (col < 0) col = 0;
                if (col > 7) col = 7;
                g_trk.sel_track = (uint8_t)(tOff + col);
                int r = (int)((ym - 20.5f) / 5.85f);
                if (r >= 0 && r < 16) g_trk.sel_step = (uint8_t)r;
                e.consume(this); return;
            } else focused = false;
        }
        TransparentWidget::onButton(e);
    }
    void onDeselect(const DeselectEvent& e) override { focused = false; TransparentWidget::onDeselect(e); }
    int keySemi(int k) {
        switch (k) {
            case GLFW_KEY_Z: case GLFW_KEY_Y: return 0; case GLFW_KEY_S: return 1; case GLFW_KEY_X: return 2;
            case GLFW_KEY_D: return 3; case GLFW_KEY_C: return 4; case GLFW_KEY_V: return 5;
            case GLFW_KEY_G: return 6; case GLFW_KEY_B: return 7; case GLFW_KEY_H: return 8;
            case GLFW_KEY_N: return 9; case GLFW_KEY_J: return 10; case GLFW_KEY_M: return 11;
            case GLFW_KEY_Q: return 12; case GLFW_KEY_2: return 13; case GLFW_KEY_W: return 14;
            case GLFW_KEY_3: return 15; case GLFW_KEY_E: return 16; case GLFW_KEY_R: return 17;
            case GLFW_KEY_5: return 18; case GLFW_KEY_T: return 19; case GLFW_KEY_6: return 20;
            case GLFW_KEY_U: return 21; default: return -1;
        }
    }
    bool handleKey(int k, int mods) {
        bool ctrl = (mods & GLFW_MOD_CONTROL) != 0, alt = (mods & GLFW_MOD_ALT) != 0, sh = (mods & GLFW_MOD_SHIFT) != 0;
        if (k == GLFW_KEY_F10) { g_vcv_help = !g_vcv_help; return true; }
        if ((!alt && k == GLFW_KEY_F9) || (ctrl && k == GLFW_KEY_L)) { g_vcv_perf = !g_vcv_perf; return true; }
        if (g_vcv_perf) {
            trk_song_file_t* ps = g_trk.active_slot ? &g_trk.slot_b : &g_trk.slot_a;
            trk_pattern_t* pp = &ps->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX];
            if (k == GLFW_KEY_ESCAPE || k == GLFW_KEY_F9) { g_vcv_perf = false; return true; }
            if (k == GLFW_KEY_SPACE) { g_trk.playing ? trk_stop(0) : trk_play(); return true; }
            if (k == GLFW_KEY_S) {
                uint8_t any = 0u;
                for (uint8_t t = 0u; t < 16u; t++) if (t != g_trk.sel_track && !pp->tracks[t].mute) any = 1u;
                for (uint8_t t = 0u; t < 16u; t++) pp->tracks[t].mute = any ? (t != g_trk.sel_track ? 1u : 0u) : 0u;
                return true;
            }
            if (k == GLFW_KEY_F) { g_trk.momentary_fill ^= 1u; return true; }
            if (k == GLFW_KEY_R) { trk_scene_randomize(); std::strcpy(g_vcv_msg, "Randomized Live Mute Scene!"); return true; }
            if (k == GLFW_KEY_M) { trk_tool_macro((uint8_t)((g_trk.macro_val + (sh ? 112u : 16u)) & 127u)); std::snprintf(g_vcv_msg, 80, "4-CC Macro: %u/127", g_trk.macro_val); return true; }
            if (k == GLFW_KEY_EQUAL || k == GLFW_KEY_KP_ADD || k == GLFW_KEY_DOWN) { uint8_t b = (g_trk.queued_pattern!=0xFFu)?g_trk.queued_pattern:g_trk.sel_pattern; trk_queue_pattern((uint8_t)((b+1u)%TRK_PATTERNS_MAX)); return true; }
            if (k == GLFW_KEY_MINUS || k == GLFW_KEY_KP_SUBTRACT || k == GLFW_KEY_UP) { uint8_t b = (g_trk.queued_pattern!=0xFFu)?g_trk.queued_pattern:g_trk.sel_pattern; trk_queue_pattern((uint8_t)((b+TRK_PATTERNS_MAX-1u)%TRK_PATTERNS_MAX)); return true; }
            if (k >= GLFW_KEY_F1 && k <= GLFW_KEY_F8) { trk_mute_scene_load((uint8_t)(k - GLFW_KEY_F1)); std::snprintf(g_vcv_msg, 80, "Loaded Mute Scene %d", (int)(k - GLFW_KEY_F1 + 1)); return true; }
            if ((k >= GLFW_KEY_1 && k <= GLFW_KEY_9) || k == GLFW_KEY_0) {
                int idx = (k == GLFW_KEY_0) ? 9 : (int)(k - GLFW_KEY_1);
                if (sh && idx < 6) idx += 10;
                if (idx < 16) { pp->tracks[idx].mute ^= 1u; g_trk.sel_track = (uint8_t)idx; }
                return true;
            }
            return true;
        }
        if (g_vcv_help) { if (k == GLFW_KEY_ESCAPE) g_vcv_help = false; else if (k == GLFW_KEY_LEFT || k == GLFW_KEY_UP) g_vcv_hpage = (g_vcv_hpage + 8) % 9; else g_vcv_hpage = (g_vcv_hpage + 1) % 9; return true; }
        if (g_vcv_bank) {
            if (k == GLFW_KEY_ESCAPE || k == GLFW_KEY_F2) { g_vcv_bank = 0; return true; }
            if (k == GLFW_KEY_UP) { g_vcv_bsel = g_vcv_bsel > 1 ? g_vcv_bsel - 1 : 16; return true; }
            if (k == GLFW_KEY_DOWN) { g_vcv_bsel = g_vcv_bsel < 16 ? g_vcv_bsel + 1 : 1; return true; }
            if (k == GLFW_KEY_S) { std::string up = asset::user(string::f("EuroTRK_BANK%02d.TRK", g_vcv_bsel)); char fn[64]; std::snprintf(fn,32,"BANK%02d.TRK",g_vcv_bsel); static uint8_t b[sizeof(trk_song_file_t)+64]; uint32_t l=trk_serialize_song(b,sizeof(b)); FILE* f=std::fopen(up.c_str(),"wb"); if(f&&l){std::fwrite(b,1,l,f);std::fclose(f);std::snprintf(g_vcv_msg,80,"Saved %s",fn);} return true; }
            if (k == GLFW_KEY_ENTER || k == GLFW_KEY_L) { std::string up = asset::user(string::f("EuroTRK_BANK%02d.TRK", g_vcv_bsel)); char fn[64]; std::snprintf(fn,32,"BANK%02d.TRK",g_vcv_bsel); FILE* f=std::fopen(up.c_str(),"rb"); if(f){static uint8_t b[sizeof(trk_song_file_t)+64]; size_t n=std::fread(b,1,sizeof(b),f);std::fclose(f);if(vcvLoadTrkBuffer(b,n))std::snprintf(g_vcv_msg,80,"Loaded %s",fn);else std::snprintf(g_vcv_msg,80,"Invalid %s",fn);} g_vcv_bank=0; return true; }
            return true;
        }
        if (g_vcv_chain) {
            trk_song_file_t* cs = g_trk.active_slot ? &g_trk.slot_b : &g_trk.slot_a;
            if (cs->chain_len == 0) trk_chain_edit(0, 0, 1, 1);
            if (k == GLFW_KEY_ESCAPE || k == GLFW_KEY_F7) { g_vcv_chain = 0; return true; }
            if (k == GLFW_KEY_UP) { g_vcv_csel = g_vcv_csel > 0 ? g_vcv_csel - 1 : cs->chain_len - 1; return true; }
            if (k == GLFW_KEY_DOWN) { g_vcv_csel = (g_vcv_csel + 1) % cs->chain_len; return true; }
            if (k == GLFW_KEY_LEFT || k == GLFW_KEY_RIGHT) { trk_chain_edit((uint8_t)g_vcv_csel, (uint8_t)((cs->chain[g_vcv_csel].pattern_idx + (k == GLFW_KEY_RIGHT ? 1u : (TRK_PATTERNS_MAX - 1u))) % TRK_PATTERNS_MAX), cs->chain[g_vcv_csel].repeats, cs->chain_len); return true; }
            if (k == GLFW_KEY_R) { uint8_t nr = (cs->chain[g_vcv_csel].repeats % 8u) + 1u; trk_chain_edit((uint8_t)g_vcv_csel, cs->chain[g_vcv_csel].pattern_idx, nr, cs->chain_len); return true; }
            if (k == GLFW_KEY_INSERT && cs->chain_len < 32) { trk_chain_edit(cs->chain_len, 0, 1, cs->chain_len + 1u); g_vcv_csel = cs->chain_len - 1; return true; }
            if (k == GLFW_KEY_DELETE && cs->chain_len > 1) { trk_chain_edit((uint8_t)g_vcv_csel, 0, 1, cs->chain_len - 1u); if (g_vcv_csel >= cs->chain_len) g_vcv_csel = cs->chain_len - 1; return true; }
            return true;
        }
        if (alt && k == GLFW_KEY_B) { g_vcv_thm = (g_vcv_thm + 1) % 3; return true; }
        if (ctrl && k == GLFW_KEY_Z) { trk_tool_undo(); std::strcpy(g_vcv_msg, "Undo"); return true; }
        if (ctrl && k == GLFW_KEY_C) { if (sh) trk_copy_pattern(); else trk_copy_track(); return true; }
        if (ctrl && k == GLFW_KEY_V) { if (sh) trk_paste_pattern(); else trk_paste_track(); return true; }
        if (alt && k == GLFW_KEY_UP) { trk_tool_transpose(1); return true; }
        if (alt && k == GLFW_KEY_DOWN) { trk_tool_transpose(-1); return true; }
        if (alt && k == GLFW_KEY_D) {
            trk_song_file_t* cs = g_trk.active_slot ? &g_trk.slot_b : &g_trk.slot_a;
            uint8_t d = trk_step_clk_div(cs->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX].tracks[g_trk.sel_track & 15u].clk_div, 1); cs->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX].tracks[g_trk.sel_track & 15u].clk_div = d; std::snprintf(g_vcv_msg, 64, "Trk %02u ClkDiv: 1/%u", (g_trk.sel_track & 15u) + 1u, d);
            return true;
        }
        trk_song_file_t* s = g_trk.active_slot ? &g_trk.slot_b : &g_trk.slot_a;
        trk_step_t* st = &s->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX].tracks[g_trk.sel_track & 15u].steps[g_trk.sel_step & 127u];
        if (k == GLFW_KEY_UP) { trk_step_cursor(-1); return true; }
        if (k == GLFW_KEY_DOWN) { trk_step_cursor(1); return true; }
        if (k == GLFW_KEY_LEFT) { g_trk.sel_track = (g_trk.sel_track + 15u) & 15u; return true; }
        if (k == GLFW_KEY_RIGHT) { g_trk.sel_track = (g_trk.sel_track + 1u) & 15u; return true; }
        if (k == GLFW_KEY_SPACE) { g_trk.playing ? trk_stop(0) : trk_play(); return true; }
        if (k == GLFW_KEY_TAB) { g_trk.sel_pattern = (g_trk.sel_pattern + 1u) % TRK_PATTERNS_MAX; return true; }
        if (k == GLFW_KEY_F1 && g_trk.octave > -2) { g_trk.octave--; return true; }
        if (k == GLFW_KEY_F2 && g_trk.octave < 3) { g_trk.octave++; return true; }
        if (k == GLFW_KEY_BACKSPACE || k == GLFW_KEY_DELETE) { st->active = 0; st->tie = 0; trk_step_cursor(1); return true; }
        if (k == GLFW_KEY_MINUS || k == GLFW_KEY_SLASH) { st->active = 0; st->tie = 1; trk_step_cursor(1); return true; }
        int sm = keySemi(k);
        if (sm >= 0) { int nn = 48 + g_trk.octave * 12 + sm; if (nn < 0) nn = 0; if (nn > 127) nn = 127; st->active = 1; st->tie = 0; st->note = (uint8_t)nn; st->prob_2pct = 50u; trk_step_cursor(1); return true; }
        return false;
    }
    void onSelectKey(const SelectKeyEvent& e) override { if ((e.action == GLFW_PRESS || e.action == GLFW_REPEAT) && handleKey(e.key, e.mods)) { e.consume(this); return; } TransparentWidget::onSelectKey(e); }
    void onHoverKey(const HoverKeyEvent& e) override { if (focused && (e.action == GLFW_PRESS || e.action == GLFW_REPEAT) && handleKey(e.key, e.mods)) { e.consume(this); return; } TransparentWidget::onHoverKey(e); }
    void drawLayer(const DrawArgs& args, int layer) override {
        if (layer != 1) return;
        NVGcontext* vg = args.vg;
        NVGcolor cyan = nvgRGB(255,255,255), lbl = nvgRGB(255,255,255), dim = nvgRGB(255,255,255), grn = nvgRGB(255,255,255);
        Vec sp = mm2px(Vec(5.8f, 7.3f)), ss = mm2px(Vec(113.4f, 113.9f));
        NVGcolor scrBg = (g_vcv_thm == 0) ? nvgRGB(44,47,52) : ((g_vcv_thm == 1) ? nvgRGB(42,50,38) : nvgRGB(13,18,26));
        nvgBeginPath(vg); nvgRoundedRect(vg, sp.x, sp.y, ss.x, ss.y, 3.f); nvgFillColor(vg, scrBg); nvgFill(vg);
        if (focused) { Vec fp = mm2px(Vec(5.5f, 7.f)), fs = mm2px(Vec(114.f, 114.5f)); nvgBeginPath(vg); nvgRect(vg, fp.x, fp.y, fs.x, fs.y); nvgStrokeColor(vg, cyan); nvgStrokeWidth(vg, 2.f); nvgStroke(vg); }
        if (g_vcv_perf) {
            trk_song_file_t* ps = g_trk.active_slot ? &g_trk.slot_b : &g_trk.slot_a;
            trk_pattern_t* pp = &ps->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX];
            nvgFontSize(vg, 10.f); nvgTextAlign(vg, NVG_ALIGN_LEFT | NVG_ALIGN_TOP);
            char hdr[96];
            if (g_trk.queued_pattern != 0xFFu)
                std::snprintf(hdr, sizeof(hdr), "LIVE PERF | P%02u -> Q:P%02u | %u BPM | %s", (g_trk.sel_pattern%TRK_PATTERNS_MAX)+1u, (g_trk.queued_pattern%TRK_PATTERNS_MAX)+1u, ps->bpm, g_trk.playing?"PLAY":"STOP");
            else
                std::snprintf(hdr, sizeof(hdr), "LIVE PERFORMANCE | PAT P%02u/64 | %u BPM | %s", (g_trk.sel_pattern%TRK_PATTERNS_MAX)+1u, ps->bpm, g_trk.playing?"PLAY":"STOP");
            nvgFillColor(vg, nvgRGB(120, 245, 190));
            nvgText(vg, sp.x + 8.f, sp.y + 6.f, hdr, nullptr);

            float gw = (ss.x - 16.f) / 4.f, gh = (ss.y - 38.f) / 4.f;
            for (int t = 0; t < 16; t++) {
                int col = t & 3, row = t >> 2;
                float cx = sp.x + 8.f + col * gw, cy = sp.y + 22.f + row * gh;
                trk_track_t* tr = &pp->tracks[t];
                bool act = (t < ps->active_tracks);
                nvgBeginPath(vg); nvgRoundedRect(vg, cx + 2.f, cy + 2.f, gw - 4.f, gh - 4.f, 3.f);
                nvgFillColor(vg, !act ? nvgRGB(30,36,46) : (tr->mute ? nvgRGB(115,34,40) : nvgRGB(28,118,92)));
                nvgFill(vg);
                if (t == g_trk.sel_track) { nvgStrokeColor(vg, nvgRGB(255,255,255)); nvgStrokeWidth(vg, 1.5f); nvgStroke(vg); }
                const char* tp = tr->type==TRK_TYPE_TRIG?"TRG":tr->type==TRK_TYPE_CLK?"CLK":tr->type==TRK_TYPE_CVMOD?"CVM":"NOT";
                char l1[32], l2[32];
                std::snprintf(l1, sizeof(l1), "T%02d %s", t + 1, tp);
                if (!act) std::snprintf(l2, sizeof(l2), "OFF");
                else if (tr->mute) std::snprintf(l2, sizeof(l2), "MUTED");
                else { uint8_t ln = tr->length ? tr->length : 16u; std::snprintf(l2, sizeof(l2), "%03u/%03u", (g_trk.cur_step[t]%ln)+1u, ln); }
                nvgFillColor(vg, !act ? nvgRGB(130,140,155) : nvgRGB(255,255,255));
                nvgFontSize(vg, 9.5f);
                nvgText(vg, cx + 6.f, cy + 6.f, l1, nullptr);
                nvgText(vg, cx + 6.f, cy + 20.f, l2, nullptr);
            }
            nvgFontSize(vg, 8.5f);
            nvgFillColor(vg, g_trk.momentary_fill ? nvgRGB(255,230,80) : nvgRGB(190,210,230));
            nvgText(vg, sp.x + 8.f, sp.y + ss.y - 13.f, "[1-0]Mute [S]Solo [F1-8]Scene [+/-]Queue [F]Fill [F9]Exit", nullptr);
            return;
        }
        if (g_vcv_help) {
            static const char* P[9][10] = {
                {"QUICK START (1/9 - EuroTRK 2.5 in 15 Seconds)",
                 "1. Connect [T01 V/O] -> VCO [V/OCT] (1V/Oct Pitch)",
                 "2. Connect [T01 GT]  -> ADSR [GATE] -> VCA [CV]",
                 "3. Connect [T01 MOD] -> Filter [FREQ CV] (14-bit CV)",
                 "4. Press [PLAY] (green LED) to hear Track 1!",
                 "5. Press [PRESET] for Techno, Amen, IDM or Electro.",
                 "6. T01-T16 work in parallel (+ 3 POLY 16-ch jacks).",
                 "", "Click screen or press Left/Right for Page 2/9",
                 "Press [MANUAL] or [F10] to return to Sequencer"},
                {"4 GROUPED CONSOLE SECTIONS (2/9 - 70 HP Layout)",
                 "1. SYSTEM & SONG: Play, Stop, Rec, Pat, Slot A/B,",
                 "   BPM, Order, Bank, Preset, Clear, Panic, Queue P, Snap/Reload.",
                 "2. ENGINE & TRACK: Trk Typ, Scale, Dir, Clk Div, Len,",
                 "   Chord, Arp, Turing, AutoLFO, Ptch Flw, ARP 0xy, CV CURV.",
                 "3. STEP & NOTE: Oct +/-, Trsp +/-, Tie, Slide, Gate%,",
                 "   Accent, Copy, Paste.",
                 "4. EFFECTS & TOOLS: Prob, Ratchet, Cond, CC Mod, TRK GRV.",
                 "Click screen or press Left/Right for Page 3/9",
                 "Press [MANUAL] or [F10] to return to Sequencer"},
                {"NEW IN 2.5: FT2 ARP 0xy, CV CURVES & TRK GROOVE (3/9)",
                 "1. [ARP 0xy] (Engine): Fast Amiga/SID step arpeggio on",
                 "   1V/Oct & MIDI (OFF/037/047/037A/047B/057/07C/0CC).",
                 "2. [CV CURV] (Engine): NerdSEQ 14-bit CVMOD curves",
                 "   (STEP/HOLD, LIN RAMP, EXP PLUCK, LOG SWELL).",
                 "3. [TRK GRV] (Effects): Per-track swing & shuffle",
                 "   (GLOBAL, 50% STR, 58% SWG, 66% HVY, 72% MPC).",
                 "", "Click screen or press Left/Right for Page 4/9",
                 "Press [MANUAL] or [F10] to return to Sequencer"},
                {"TURING, CHORDS & STEP EXPRESSION (4/9)",
                 "1. [TURING]: Turing Machine Lock (OFF/25/50/75/100%).",
                 "2. [CHORD]: Polyphonic chords (MAJ/MIN/SUS4/7TH/OCT).",
                 "3. [ACCENT] / [GATE %] (25-100%) / [PROB] / [RATCHET].",
                 "4. [CC MOD]: Manual 0-127 level on 14-bit [MOD].",
                 "5. [P.FILL]: Live Performance FILL trigger mode.",
                 "6. [OCTVIZE]/[REVERSE]/[INVERT]/[ROTATE]/[FILL].",
                 "", "Click screen or press Left/Right for Page 5/9",
                 "Press [MANUAL] or [F10] to return to Sequencer"},
                {"2048-STEP ENGINE & AUTO-SCROLL (5/9 - P01-P16)",
                 "1. Each pattern holds up to 128 steps (000-127).",
                 "2. Display auto-scrolls in 16-step blocks during play",
                 "   and when moving cursor with Up/Down arrows.",
                 "3. Moving past step 127 auto-advances to the next",
                 "   pattern in Song Order (P01 -> P02 -> ... -> P16)!",
                 "4. [LEN] sets track length (16/12/8/7/5/4 steps).",
                 "", "Click screen or press Left/Right for Page 6/9",
                 "Press [MANUAL] or [F10] to return to Sequencer"},
                {"KEYBOARD EDITING (6/9 - Writing Melodies)",
                 "1. CLICK inside this screen (cyan border = [KBD]).",
                 "2. ARROWS move across 16 Tracks & 2048 Steps (P01-P16).",
                 "3. Z-M (lower oct) & Q-U (upper oct) enter notes.",
                 "4. SUSTAIN ('-' key or [TIE ===]): Holds previous note.",
                 "5. CLEAR (Backspace/Del or [CLEAR]): Erases step (---).",
                 "6. Space:Play/Stop | Tab:Next Pat | F1/F2:Oct | Alt+B:Theme",
                 "", "Click screen or press Left/Right for Page 7/9",
                 "Press [MANUAL] or [F10] to return to Sequencer"},
                {"MIDI & .TRK SONG IMPORT (7/9 - Full Song Compatibility)",
                 "1. Right-click -> 'Import .MID File...': Imports Standard",
                 "   MIDI files up to 2048 steps (16 patterns) and builds",
                 "   the Song Order chain (P01 -> P02 -> ...) automatically!",
                 "2. Right-click -> 'Load .TRK Song...' / 'Save .TRK Song...':",
                 "   100% binary compatible with Windows PC, Linux, Pi & FM-1.",
                 "3. Right-click -> 'Export .MID File...' exports to any DAW.",
                 "", "Click screen or press Left/Right for Page 8/9",
                 "Press [MANUAL] or [F10] to return to Sequencer"},
                {"CREATIVE PATCH RECIPES (8/9 - Unique EuroTRK Tricks)",
                 "1. SID CHIP LEAD: Enable [ARP 0xy] (037 Min) on T01 for",
                 "   classic monophonic chiptune chords on a single VCO!",
                 "2. LPG PLUCK CV: Set [CV CURV] to EXP PLUCK and patch",
                 "   [T01 MOD] -> Lowpass Gate / Filter Cutoff!",
                 "3. POLYMETRIC GROOVE: Set T01 Kick to 50% STR and T03",
                 "   Hi-Hats to 66% HVY via [TRK GRV]!",
                 "", "Click screen or press Left/Right for Page 9/9",
                 "Press [MANUAL] or [F10] to return to Sequencer"},
                {"THE EUROTRK ECOSYSTEM (9/9 - PC, Linux, Pi & FM-1)",
                 "Take your .TRK songs anywhere with 100% file compatibility:",
                 "1. WINDOWS & LINUX DESKTOP: Standalone 16-track studio app.",
                 "2. RASPBERRY PI: Dedicated headless / touchscreen hardware mode.",
                 "3. M-VAVE FM-1: Standalone hardware (use USB MIDI Host for CM1A!).",
                 "4. ALL 51 FUNCTIONS (FEATURE COMPLETE): 16 patterns (2048 steps), Turing, ARP 0xy.",
                 "5. Free Download: https://github.com",
                 "   (Or right-click module -> 'Download EuroTRK for PC/Pi/FM-1')",
                 "Click screen or press Left/Right for Page 1/9",
                 "Press [MANUAL] or [F10] to return to Sequencer"}
            };
            for (int i = 0; i < 10; i++) txt(vg, 7.5f, 15.f + i * 10.2f, i == 0 ? 11.8f : 10.6f, (i == 0 || i == 9) ? cyan : (i == 8 ? grn : lbl), NVG_ALIGN_LEFT, P[g_vcv_hpage % 9][i]);
        } else if (g_vcv_bank) {
            txt(vg, 7.5f, 14.f, 11.8f, cyan, NVG_ALIGN_LEFT, "SONG BANK (B01-B16) | [UP/DN] Select [S] Save [ENTER] Load [ESC] Close");
            for (int i = 0; i < 16; i++) {
                float ym = 21.f + i * 5.8f; int sel = (i + 1 == g_vcv_bsel);
                char fn[64], row[96]; std::string up = asset::user(string::f("EuroTRK_BANK%02d.TRK", i + 1)); std::snprintf(fn, 64, "BANK%02d.TRK", i + 1);
                FILE* fp = std::fopen(up.c_str(), "rb"); int ex = 0; if (fp) { ex = 1; std::fclose(fp); }
                std::snprintf(row, 96, "%s BANK %02d : %-18s [%s]", sel ? ">>" : "  ", i + 1, ex ? fn : "<EMPTY>", ex ? "READY" : "FREE");
                txt(vg, 8.5f, ym, 12.2f, sel ? grn : (ex ? lbl : dim), NVG_ALIGN_LEFT, row);
            }
        } else if (g_vcv_chain) {
            trk_song_file_t* cs = g_trk.active_slot ? &g_trk.slot_b : &g_trk.slot_a;
            if (cs->chain_len == 0) trk_chain_edit(0, 0, 1, 1);
            txt(vg, 7.5f, 14.f, 11.4f, cyan, NVG_ALIGN_LEFT, "SONG ORDER LIST | [UP/DN] Row [L/R] Pat [R] Reps [INS/DEL] [ESC] Close");
            for (int i = 0; i < cs->chain_len && i < 15; i++) {
                float ym = 21.5f + i * 6.0f; char row[96];
                std::snprintf(row, 96, "%s Pos %02d : Pattern P%u  |  Repeats: x%u  %s", i == g_vcv_csel ? ">>" : "  ", i + 1, cs->chain[i].pattern_idx + 1, cs->chain[i].repeats, (g_trk.playing && i == g_trk.chain_pos) ? "[PLAYING]" : "");
                txt(vg, 8.5f, ym, 10.6f, i == g_vcv_csel ? grn : lbl, NVG_ALIGN_LEFT, row);
            }
        } else {
            trk_song_file_t* s = g_trk.active_slot ? &g_trk.slot_b : &g_trk.slot_a;
            uint8_t pi = g_trk.sel_pattern % TRK_PATTERNS_MAX, cur = g_trk.cur_step[0] & 127u;
            int rOff = g_trk.playing ? ((cur / 16u) * 16) : (((g_trk.sel_step & 127u) / 16u) * 16);
            trk_pattern_t* pat = &s->patterns[pi];
            char hdr[96]; std::snprintf(hdr, sizeof(hdr), "EUROTRK-16 | %.8s | SL:%c | P%02u | %uBPM | [%s]%s", s->name, g_trk.active_slot ? 'B' : 'A', pi + 1, s->bpm, g_trk.playing ? "PLAY" : "STOP", g_vcv_rec ? " [REC]" : (focused ? " [KBD]" : ""));
            txt(vg, 7.5f, 12.8f, 13.2f, g_vcv_rec ? nvgRGB(255,105,105) : (g_trk.playing ? grn : cyan), NVG_ALIGN_LEFT, hdr);
            txt(vg, 7.5f, 18.5f, 12.2f, dim, NVG_ALIGN_LEFT, "ST");
            int tOff = ((g_trk.sel_track & 15u) >= 8) ? 8 : 0;
            for (int i = 0; i < 8; i++) {
                int t = tOff + i;
                char hd[8]; bool m = pat->tracks[t].mute != 0; uint8_t cd = pat->tracks[t].clk_div;
                if (m) std::snprintf(hd, 8, "M%02d", t + 1);
                else if (cd > 128u) std::snprintf(hd, 8, "T%dx%u", t + 1, cd - 128u);
                else if (cd > 1u) std::snprintf(hd, 8, "T%d/%u", t + 1, cd);
                else std::snprintf(hd, 8, "T%02d", t + 1);
                float xm = 19.5f + i * 12.6f;
                if (t == (int)(g_trk.sel_track & 15u)) { Vec hp = mm2px(Vec(xm - 4.8f, 14.5f)), hs = mm2px(Vec(11.2f, 5.2f)); nvgBeginPath(vg); nvgRect(vg, hp.x, hp.y, hs.x, hs.y); nvgFillColor(vg, nvgRGB(0,185,220)); nvgFill(vg); }
                txt(vg, xm, 18.6f, 15.5f, m ? nvgRGB(255,110,110) : (t == (int)(g_trk.sel_track & 15u) ? nvgRGB(10,15,20) : lbl), NVG_ALIGN_CENTER, hd);
            }
            static const char* NN[12] = {"C-","C#","D-","D#","E-","F-","F#","G-","G#","A-","A#","B-"};
            for (int row = 0; row < 16; row++) {
                int r = rOff + row;
                float ym = 24.8f + row * 5.85f;
                if ((r % 4) == 0) { Vec b4 = mm2px(Vec(6.8f, ym - 3.8f)), s4 = mm2px(Vec(111.4f, 5.3f)); nvgBeginPath(vg); nvgRect(vg, b4.x, b4.y, s4.x, s4.y); nvgFillColor(vg, nvgRGBA(255,255,255,22)); nvgFill(vg); }
                if (r == cur && g_trk.playing) { Vec bp = mm2px(Vec(6.8f, ym - 3.8f)), bs = mm2px(Vec(111.4f, 5.3f)); nvgBeginPath(vg); nvgRect(vg, bp.x, bp.y, bs.x, bs.y); nvgFillColor(vg, nvgRGBA(0,185,220,75)); nvgFill(vg); }
                char rn[5]; std::snprintf(rn, 5, "%03d", r); txt(vg, 7.2f, ym, 12.8f, lbl, NVG_ALIGN_LEFT, rn);
                for (int i = 0; i < 8; i++) {
                    int t = tOff + i;
                    float xm = 19.5f + i * 12.6f;
                    if (t == (int)(g_trk.sel_track & 15u) && r == (int)(g_trk.sel_step & 127u)) { Vec cp = mm2px(Vec(xm - 4.8f, ym - 3.7f)), cs = mm2px(Vec(11.2f, 5.1f)); nvgBeginPath(vg); nvgRect(vg, cp.x, cp.y, cs.x, cs.y); nvgFillColor(vg, g_vcv_rec ? nvgRGB(255,95,95) : nvgRGB(0, 185, 220)); nvgFill(vg); }
                    trk_track_t* trk = &pat->tracks[t]; trk_step_t* st = &trk->steps[r]; char cell[8];
                    if (trk->type == TRK_TYPE_CLK) {
                        uint8_t cd = trk->clk_div ? trk->clk_div : 1u;
                        if (cd > 128u) std::snprintf(cell, 8, "CL%u", cd - 128u);
                        else if ((r % cd) == 0) std::strcpy(cell, "CLK");
                        else std::strcpy(cell, "---");
                    } else if (trk->type == TRK_TYPE_CVMOD) {
                        if (st->tie) std::strcpy(cell, "==="); else if (st->active) std::snprintf(cell, 8, "%03u", st->note & 0x7Fu); else std::strcpy(cell, "---");
                    } else if (trk->type == TRK_TYPE_TRIG) {
                        if (st->active) std::strcpy(cell, "TRG"); else std::strcpy(cell, "---");
                    } else {
                        if (st->tie) std::strcpy(cell, "==="); else if (st->active) std::snprintf(cell, 8, "%s%d", NN[st->note % 12], (st->note / 12) - 1); else std::strcpy(cell, "---");
                    }
                    txt(vg, xm, ym, 16.5f, (t == (int)(g_trk.sel_track & 15u) && r == (int)(g_trk.sel_step & 127u)) ? nvgRGB(10,15,20) : lbl, NVG_ALIGN_CENTER, cell);
                }
            }
            txt(vg, 7.5f, 120.2f, 11.4f, grn, NVG_ALIGN_LEFT, g_vcv_msg);
        }
        auto grpBox = [&](float x, float y, float w, float h, NVGcolor col) {
            nvgBeginPath(vg); nvgRoundedRect(vg, mm2px(x), mm2px(y), mm2px(w), mm2px(h), mm2px(1.8f));
            nvgFillColor(vg, nvgRGBA(255, 255, 255, 6)); nvgFill(vg);
            nvgStrokeColor(vg, col); nvgStrokeWidth(vg, 1.8f); nvgStroke(vg);
        };
        grpBox(122.0f,  8.5f, 82.2f, 40.5f, nvgRGBA(70, 210, 255, 150));
        grpBox(122.0f, 50.3f, 82.2f, 40.5f, nvgRGBA(80, 235, 145, 150));
        grpBox(122.0f, 92.1f, 82.2f, 29.2f, nvgRGBA(255, 195, 70, 150));
        grpBox(205.8f,  8.5f, 34.4f, 112.8f, nvgRGBA(215, 130, 255, 150));
        txt(vg, 61.0f, 6.2f, 11.4f, cyan, NVG_ALIGN_CENTER, "EUROTRK 2.5.2");
        txt(vg, 61.0f, 124.8f, 8.8f, nvgRGB(190, 200, 215), NVG_ALIGN_CENTER, "RUPOKUPO");
        txt(vg, 163.1f, 11.4f, 7.6f, cyan, NVG_ALIGN_CENTER, "SYSTEM & SONG");
        txt(vg, 163.1f, 53.2f, 7.6f, grn, NVG_ALIGN_CENTER, "ENGINE & TRACK");
        txt(vg, 163.1f, 94.6f, 7.6f, nvgRGB(255, 195, 70), NVG_ALIGN_CENTER, "STEP & NOTE");
        txt(vg, 223.30f, 11.4f, 7.6f, nvgRGB(215, 130, 255), NVG_ALIGN_CENTER, "EFFECTS & TOOLS");
        static const char* BL[8][5] = {
            {"PLAY", "STOP", "REC", "PAT", "SLOT A/B"},
            {"BPM", "ORDER", "BANK", "PRESET", "CLEAR"},
            {"PANIC", "QUEUE P", "UNDO", "SNAP", "RELOAD"},
            {"TRK TYP", "SCALE", "DIR", "CLK DIV", "LEN"},
            {"CHORD", "ARP", "TURING", "AUTOLFO", "PTCH FLW"},
            {"MUTE", "SOLO", "GROOVE", "ARP 0xy", "CV CURV"},
            {"OCT -", "OCT +", "TRSP +1", "TRSP -1", "TIE ==="},
            {"SLIDE", "GATE %", "ACCENT", "COPY", "PASTE"}
        };
        float bx[5] = {131.1f, 147.1f, 163.1f, 179.1f, 195.1f};
        float by_lbl[8] = {17.0f, 28.8f, 40.6f, 58.8f, 70.6f, 82.4f, 100.6f, 112.4f};
        for (int r = 0; r < 8; r++) for (int c = 0; c < 5; c++) {
            bool resv = (BL[r][c][0] == '2' && BL[r][c][1] == '.');
            txt(vg, bx[c], by_lbl[r], 9.4f, resv ? nvgRGBA(160, 175, 190, 120) : nvgRGB(255, 255, 255), NVG_ALIGN_CENTER, BL[r][c]);
        }
        static const char* FX_BL[8][2] = {
            {"PROB", "RATCHET"}, {"COND", "CC MOD"}, {"HUMANIZ", "GEN"}, {"FILL", "P.FILL"},
            {"OCTVIZE", "REVERSE"}, {"INVERT", "ROTATE"}, {"TRK GRV", "RR VOIC"}, {"ORD SCN", "RHYTHM"}
        };
        float fxx[2] = {214.0f, 232.6f};
        for (int r = 0; r < 8; r++) for (int c = 0; c < 2; c++) {
            bool resv = (FX_BL[r][c][0] == '2' && FX_BL[r][c][1] == '.');
            txt(vg, fxx[c], 17.0f + r * 13.4f, 9.2f, resv ? nvgRGBA(160, 175, 190, 120) : nvgRGB(255, 255, 255), NVG_ALIGN_CENTER, FX_BL[r][c]);
        }
        txt(vg, 358.8f, 32.0f, 8.4f, cyan, NVG_ALIGN_CENTER, "CV MOD"); static const char* CVL[4]={"CV TUR","CV PRB","CV TRP","CV PAT"}; for(int i=0;i<4;i++) txt(vg, 358.8f, 39.2f+i*14.8f, 7.8f, lbl, NVG_ALIGN_CENTER, CVL[i]); static const char* VL[8] = {"CLK IN", "RST IN", "REC V/O", "REC GT", "CLK OUT", "P.V/O", "P.GT", "P.CV"};
        txt(vg, 252.2f, 10.2f, 9.6f, cyan, NVG_ALIGN_CENTER, "SYNC/IO");
        for (int i = 0; i < 8; i++) txt(vg, 252.2f, 15.6f + i * 13.4f, 8.4f, lbl, NVG_ALIGN_CENTER, VL[i]);
        txt(vg, 310.0f, 10.2f, 11.4f, lbl, NVG_ALIGN_CENTER, "48 MONO OUTPUTS (CH 01-16)");
        for (int c = 0; c < 8; c++) { float y = 17.5f + c * 12.6f; char l1[6], l2[6]; std::snprintf(l1, 6, "T%02d", c + 1); std::snprintf(l2, 6, "T%02d", c + 9); txt(vg, 265.0f, y + 6.5f, 10.2f, lbl, NVG_ALIGN_LEFT, l1); txt(vg, 312.0f, y + 6.5f, 10.2f, lbl, NVG_ALIGN_LEFT, l2); }
        txt(vg, 277.0f, 16.2f, 9.4f, lbl, NVG_ALIGN_CENTER, "V/O"); txt(vg, 285.8f, 16.2f, 9.4f, lbl, NVG_ALIGN_CENTER, "GT"); txt(vg, 294.6f, 16.2f, 9.4f, lbl, NVG_ALIGN_CENTER, "MOD");
        txt(vg, 324.0f, 16.2f, 9.4f, lbl, NVG_ALIGN_CENTER, "V/O"); txt(vg, 332.8f, 16.2f, 9.4f, lbl, NVG_ALIGN_CENTER, "GT"); txt(vg, 341.6f, 16.2f, 9.4f, lbl, NVG_ALIGN_CENTER, "MOD");
    }
};
struct EuroTRK16Widget : ModuleWidget {
    EuroTRK16Widget(EuroTRK16* module) {
        setModule(module); setPanel(createPanel(asset::plugin(pluginInstance, "res/EuroTRK.svg")));
        addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, 0))); addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, 0)));
        addChild(createWidget<ScrewSilver>(Vec(RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH))); addChild(createWidget<ScrewSilver>(Vec(box.size.x - 2 * RACK_GRID_WIDTH, RACK_GRID_HEIGHT - RACK_GRID_WIDTH)));
        auto* disp = new EuroTRKDisplay(module); disp->box.pos = Vec(0, 0); disp->box.size = box.size; addChild(disp);

        int grid[8][5] = {
            {EuroTRK16::PLAY_PARAM, EuroTRK16::STOP_PARAM, EuroTRK16::REC_PARAM, EuroTRK16::PAT_PARAM, EuroTRK16::SLOT_PARAM},
            {EuroTRK16::BPM_PARAM, EuroTRK16::ORDER_PARAM, EuroTRK16::BANK_PARAM, EuroTRK16::PRESET_PARAM, EuroTRK16::CLEAR_PARAM},
            {EuroTRK16::SAVE_PARAM, EuroTRK16::LOAD_PARAM, EuroTRK16::UNDO_PARAM, EuroTRK16::THEME_PARAM, EuroTRK16::MANUAL_PARAM},
            {EuroTRK16::TRKTYP_PARAM, EuroTRK16::SCALE_PARAM, EuroTRK16::DIR_PARAM, EuroTRK16::CLKDIV_PARAM, EuroTRK16::LEN_PARAM},
            {EuroTRK16::CHORD_PARAM, EuroTRK16::ARP_PARAM, EuroTRK16::TURING_PARAM, EuroTRK16::LFO_PARAM, EuroTRK16::CVPOL_PARAM},
            {EuroTRK16::MUTE_PARAM, EuroTRK16::SOLO_PARAM, EuroTRK16::GROOVE_PARAM, EuroTRK16::STEP_ARP_PARAM, EuroTRK16::CV_CURVE_PARAM},
            {EuroTRK16::OCTDN_PARAM, EuroTRK16::OCTUP_PARAM, EuroTRK16::TRSPUP_PARAM, EuroTRK16::TRSPDN_PARAM, EuroTRK16::TIE_PARAM},
            {EuroTRK16::SLIDE_PARAM, EuroTRK16::GATEP_PARAM, EuroTRK16::ACC_PARAM, EuroTRK16::COPY_PARAM, EuroTRK16::PASTE_PARAM}
        };
        float bx[5] = {131.1f, 147.1f, 163.1f, 179.1f, 195.1f};
        float by_btn[8] = {21.2f, 33.0f, 44.8f, 63.0f, 74.8f, 86.6f, 104.8f, 116.6f};
        for (int r = 0; r < 8; r++) for (int c = 0; c < 5; c++) {
            if (grid[r][c] < 0) continue;
            if (grid[r][c] == EuroTRK16::BPM_PARAM) addParam(createParamCentered<Trimpot>(mm2px(Vec(bx[c], by_btn[r])), module, grid[r][c]));
            else addParam((r < 3) ? (ParamWidget*)createLightParamCentered<VCVLightBezel<BlueLight>>(mm2px(Vec(bx[c], by_btn[r])), module, grid[r][c], EuroTRK16::GRP_BLUE) : (r < 6) ? (ParamWidget*)createLightParamCentered<VCVLightBezel<GreenLight>>(mm2px(Vec(bx[c], by_btn[r])), module, grid[r][c], EuroTRK16::GRP_GRN) : (ParamWidget*)createLightParamCentered<VCVLightBezel<YellowLight>>(mm2px(Vec(bx[c], by_btn[r])), module, grid[r][c], EuroTRK16::GRP_YEL));
        }
        int fx_grid[8][2] = {
            {EuroTRK16::PROB_PARAM, EuroTRK16::RATCH_PARAM}, {EuroTRK16::COND_PARAM, EuroTRK16::CCMOD_PARAM},
            {EuroTRK16::HUM_PARAM, EuroTRK16::GEN_PARAM}, {EuroTRK16::FILL_PARAM, EuroTRK16::PFILL_PARAM},
            {EuroTRK16::OCTV_PARAM, EuroTRK16::REV_PARAM}, {EuroTRK16::INV_PARAM, EuroTRK16::ROT_PARAM},
            {EuroTRK16::TRK_GROOVE_PARAM, EuroTRK16::RR_VOICE_PARAM}, {EuroTRK16::ORD_SCENE_PARAM, EuroTRK16::RHY_PRESET_PARAM}
        };
        float fxx[2] = {214.0f, 232.6f};
        for (int r = 0; r < 8; r++) for (int c = 0; c < 2; c++) {
            if (fx_grid[r][c] >= 0) addParam(createLightParamCentered<VCVLightBezel<RedLight>>(mm2px(Vec(fxx[c], 21.2f + r * 13.4f)), module, fx_grid[r][c], EuroTRK16::GRP_RED));
        }
        addChild(createLightCentered<SmallLight<GreenLight>>(mm2px(Vec(125.0f, 21.2f)), module, EuroTRK16::PLAY_LIGHT));
        addChild(createLightCentered<SmallLight<RedLight>>(mm2px(Vec(163.1f, 21.2f)), module, EuroTRK16::REC_LIGHT));
        addChild(createLightCentered<SmallLight<GreenLight>>(mm2px(Vec(189.2f, 21.2f)), module, EuroTRK16::SLOT_A_LIGHT));
        addChild(createLightCentered<SmallLight<YellowLight>>(mm2px(Vec(200.8f, 21.2f)), module, EuroTRK16::SLOT_B_LIGHT));

        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(358.8f, 44.5f + 0 * 14.8f)), module, EuroTRK16::CV_TUR_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(358.8f, 44.5f + 1 * 14.8f)), module, EuroTRK16::CV_PRB_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(358.8f, 44.5f + 2 * 14.8f)), module, EuroTRK16::CV_TRP_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(358.8f, 44.5f + 3 * 14.8f)), module, EuroTRK16::CV_PAT_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(252.2f, 20.4f + 0 * 13.4f)), module, EuroTRK16::CLK_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(252.2f, 20.4f + 1 * 13.4f)), module, EuroTRK16::RST_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(252.2f, 20.4f + 2 * 13.4f)), module, EuroTRK16::REC_VOCT_INPUT));
        addInput(createInputCentered<PJ301MPort>(mm2px(Vec(252.2f, 20.4f + 3 * 13.4f)), module, EuroTRK16::REC_GATE_INPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(252.2f, 20.4f + 4 * 13.4f)), module, EuroTRK16::CLK_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(252.2f, 20.4f + 5 * 13.4f)), module, EuroTRK16::VOCT_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(252.2f, 20.4f + 6 * 13.4f)), module, EuroTRK16::GATE_OUTPUT));
        addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(252.2f, 20.4f + 7 * 13.4f)), module, EuroTRK16::CVMOD_OUTPUT));

        for (int c = 0; c < 16; c++) {
            float y = 23.2f + (c % 8) * 12.6f, x0 = (c < 8) ? 277.0f : 324.0f;
            addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(x0, y)), module, EuroTRK16::MONO_VOCT + c));
            addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(x0 + 8.8f, y)), module, EuroTRK16::MONO_GATE + c));
            addOutput(createOutputCentered<PJ301MPort>(mm2px(Vec(x0 + 17.6f, y)), module, EuroTRK16::MONO_CVMOD + c));
        }
    }
    void appendContextMenu(Menu* menu) override {
        EuroTRK16* mod = getModule<EuroTRK16>();
        if (mod) { menu->addChild(new MenuSeparator); menu->addChild(createMenuLabel("External MIDI Output (CM1A / FM-1)")); appendMidiMenu(menu, &mod->midiOut); }
        menu->addChild(new MenuSeparator);
        menu->addChild(createMenuItem("Cycle CVMOD Polarity (Bipolar / Unipolar / Ducking)", "Alt+F8", []() { uint8_t tr = g_trk.sel_track % 16u; uint8_t np = (g_trk.cv_pol[tr] + 1u) % 3u; static const char* PN[3]={"Bipolar -5..+5V","Unipolar 0..+5V","Invert/Ducking"}; trk_tool_cv_pol(np); std::snprintf(g_vcv_msg, 80, "CV T%02u: %s", tr+1u, PN[np]); }));
        menu->addChild(createMenuItem("Cycle Screen Theme (Grey / Olive / Blue)", "Alt+B", []() { g_vcv_thm = (g_vcv_thm + 1) % 3; }));
        menu->addChild(createMenuItem("Toggle Clock Mode (Internal Master / External MIDI Slave)", "", []() { g_vcv_ext_midi_clk = !g_vcv_ext_midi_clk; g_trk.ext_clk_active = g_vcv_ext_midi_clk ? 1u : 0u; std::snprintf(g_vcv_msg, 80, "Clock Mode: %s", g_vcv_ext_midi_clk ? "EXT MIDI SLAVE" : "INTERNAL MASTER"); }));
        menu->addChild(createMenuItem("Toggle Soft MIDI / CV Thru & Merge", "", []() { g_trk.midi_thru ^= 1u; std::snprintf(g_vcv_msg, 80, "Soft MIDI/CV Thru: %s", g_trk.midi_thru ? "ON" : "OFF"); }));
        menu->addChild(createMenuItem("Track Pitch Follow (OFF / T01 / T02 / T03 / T04)", "", []() {
            trk_song_file_t* s = g_trk.active_slot ? &g_trk.slot_b : &g_trk.slot_a;
            trk_track_t* tt = &s->patterns[g_trk.sel_pattern % TRK_PATTERNS_MAX].tracks[g_trk.sel_track & 15u];
            uint8_t nf = (tt->pitch_follow + 1u) % 5u; trk_tool_pitch_follow(nf);
            if (nf == 0) std::snprintf(g_vcv_msg, 80, "T%02u Pitch Follow: OFF", (g_trk.sel_track & 15u) + 1u);
            else std::snprintf(g_vcv_msg, 80, "T%02u Follows Pitch of T%02u", (g_trk.sel_track & 15u) + 1u, nf);
        }));
        menu->addChild(createMenuItem("Apply Clave / Filter Rhythm Preset", "", []() {
            static uint8_t rp = 0; const char* nm = trk_tool_rhythm_preset(rp++);
            std::snprintf(g_vcv_msg, 80, "T%02u Rhythm: %s", (g_trk.sel_track & 15u) + 1u, nm);
        }));
        menu->addChild(createMenuItem("EuroTRK Ecosystem (PC / Pi / FM-1)", "", []() { g_vcv_help = true; g_vcv_hpage = 8; }));
        menu->addChild(createMenuItem("Download EuroTRK for PC / Pi / FM-1...", "", []() { system::openBrowser("https://github.com/Rupokupo/FM1-Eurorack/releases/latest"); }));
        menu->addChild(createMenuItem("Open Full VCV Manual (English)...", "", []() {
            system::openBrowser(asset::plugin(pluginInstance, "EuroTRK-VCV-v2.5.2-Manual-EN.txt"));
        }));
        menu->addChild(createMenuItem("Open Full VCV Manual (Svenska)...", "", []() {
            system::openBrowser(asset::plugin(pluginInstance, "EuroTRK-VCV-v2.5.2-Manual-SWE.txt"));
        }));
        menu->addChild(createMenuItem("Toggle Quick Reference on LCD", "F10", []() { g_vcv_help = !g_vcv_help; g_vcv_hpage = 0; }));
        menu->addChild(createMenuItem("Toggle Track MIDI Channel Aftertouch (0xD0)", "", []() { uint8_t t = g_trk.sel_track % 16u; g_trk.aftertouch_out[t] ^= 1u; std::snprintf(g_vcv_msg, 80, "T%02u MIDI Aftertouch (0xD0): %s", t + 1u, g_trk.aftertouch_out[t] ? "ON" : "OFF"); }));
        menu->addChild(createMenuItem("Morph to Next Mute Scene (2 Tracks/Bar)", "", []() { static uint8_t ms=0; trk_scene_morph_start(ms); std::snprintf(g_vcv_msg, 80, "Morphing -> Mute Scene S%u", ms + 1u); ms = (uint8_t)((ms + 1u) & 7u); }));
        menu->addChild(createMenuItem("Randomize Live Mute Scene (Min 3 Active)", "", []() { trk_scene_randomize(); std::strcpy(g_vcv_msg, "Randomized Live Mute Scene!"); }));
        menu->addChild(createMenuItem("Toggle Turing Mode (Scale-Aware Step / Classic Jump)", "", []() {
            g_trk.turing_scale_step ^= 1u;
            std::snprintf(g_vcv_msg, 80, "Turing Mode: %s", g_trk.turing_scale_step ? "SCALE-AWARE (+/-1-2 DEG)" : "CLASSIC JUMP");
        }));
        menu->addChild(createMenuItem("Cycle Track Logic Gate (OFF / AND / OR / XOR / NOT)", "", []() {
            uint8_t t = g_trk.sel_track % 16u, sc = g_trk.logic_src[t];
            static const char* LO[5] = {"OFF", "AND", "OR", "XOR", "NOT"};
            trk_tool_logic((uint8_t)((g_trk.logic_op[t] + 1u) % 5u), sc & 15u, (sc >> 4) & 15u);
            std::snprintf(g_vcv_msg, 80, "T%02u Logic: %s (T%02u, T%02u)", t + 1u, LO[g_trk.logic_op[t] % 5u], (sc & 15u) + 1u, ((sc >> 4) & 15u) + 1u);
        }));
        menu->addChild(createMenuItem("Cycle Track Logic Sources (A / B)", "", []() {
            uint8_t t = g_trk.sel_track % 16u, sc = (uint8_t)(g_trk.logic_src[t] + 1u);
            trk_tool_logic(g_trk.logic_op[t], sc & 15u, (sc >> 4) & 15u);
            std::snprintf(g_vcv_msg, 80, "T%02u Logic Src: T%02u & T%02u", t + 1u, (sc & 15u) + 1u, ((sc >> 4) & 15u) + 1u);
        }));
        menu->addChild(createMenuItem("Toggle Live Performance View (Mute / Solo / Queue)", "F9", []() { g_vcv_perf = !g_vcv_perf; g_vcv_help = false; }));
        menu->addChild(createMenuItem("Load .TRK Song...", "", [=]() {
            osdialog_filters* flt = osdialog_filters_parse("EuroTRK Song:trk,TRK");
            char* path = osdialog_file(OSDIALOG_OPEN, nullptr, nullptr, flt); osdialog_filters_free(flt);
            if (path) { FILE* f = std::fopen(path, "rb"); if (f) { static uint8_t b[sizeof(trk_song_file_t)+64]; size_t n = std::fread(b,1,sizeof(b),f); std::fclose(f); if(vcvLoadTrkBuffer(b,n)) std::snprintf(g_vcv_msg,80,"Loaded .TRK (%u BPM)",(g_trk.active_slot?g_trk.slot_b:g_trk.slot_a).bpm); else std::strcpy(g_vcv_msg,"Error: Invalid .TRK file"); } std::free(path); }
        }));
        menu->addChild(createMenuItem("Save .TRK Song...", "", []() {
            osdialog_filters* flt = osdialog_filters_parse("EuroTRK Song:trk,TRK");
            char* path = osdialog_file(OSDIALOG_SAVE, nullptr, "SONG01.TRK", flt); osdialog_filters_free(flt);
            if (path) {
                std::string sp(path); std::free(path);
                if (sp.size() < 4 || (sp.substr(sp.size()-4) != ".TRK" && sp.substr(sp.size()-4) != ".trk")) sp += ".TRK";
                static uint8_t b[sizeof(trk_song_file_t)+64]; uint32_t l = trk_serialize_song(b,sizeof(b));
                FILE* f = std::fopen(sp.c_str(),"wb");
                if(f&&l){std::fwrite(b,1,l,f);std::fclose(f);std::snprintf(g_vcv_msg,80,"Saved .TRK (%.1f KB RLE)", l/1024.0f);}
            }
        }));
        menu->addChild(createMenuItem("Import .MID File...", "", []() {
            osdialog_filters* flt = osdialog_filters_parse("Standard MIDI:mid,midi,MID");
            char* path = osdialog_file(OSDIALOG_OPEN, nullptr, nullptr, flt); osdialog_filters_free(flt);
            if (path) {
                FILE* f = std::fopen(path, "rb");
                if (f) {
                    std::fseek(f, 0, SEEK_END); long sz = std::ftell(f); std::fseek(f, 0, SEEK_SET);
                    if (sz > 14 && sz < 4 * 1024 * 1024) {
                        std::vector<uint8_t> mb((size_t)sz);
                        if (std::fread(mb.data(), 1, (size_t)sz, f) != (size_t)sz) sz = 0;
                        int np = trk_import_mid(mb.data(), mb.size());
                        if (np > 0) {
                            g_trk.slot_a.active_tracks = g_trk.slot_b.active_tracks = 16;
                            std::snprintf(g_vcv_msg, 80, "Imported .MID (%d pat%s, %u BPM)", np, np > 1 ? "s P1->Pn" : "", g_trk.slot_a.bpm);
                        } else std::strcpy(g_vcv_msg, "Invalid .MID File");
                    }
                    std::fclose(f);
                }
                std::free(path);
            }
        }));
        menu->addChild(createMenuItem("Export .MID File...", "", []() {
            osdialog_filters* flt = osdialog_filters_parse("Standard MIDI:mid,MID");
            char* path = osdialog_file(OSDIALOG_SAVE, nullptr, "EuroTRK.mid", flt); osdialog_filters_free(flt);
            if (path) { std::string mp(path); std::free(path); if (mp.size() < 4 || (mp.substr(mp.size()-4) != ".mid" && mp.substr(mp.size()-4) != ".MID")) mp += ".mid"; static uint8_t mb[32768]; uint32_t ml = trk_export_mid(mb,sizeof(mb)); FILE* f = std::fopen(mp.c_str(),"wb"); if(f&&ml){std::fwrite(mb,1,ml,f);std::fclose(f);std::strcpy(g_vcv_msg,"Exported .MID File");} }
        }));
    }
};
Model* modelEuroTRK16 = createModel<EuroTRK16, EuroTRK16Widget>("EuroTRK16");
