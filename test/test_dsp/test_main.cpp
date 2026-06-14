#include <unity.h>
#include <math.h>

#include "SpikeDetector.h"
#include "BackgroundLevel.h"
#include "EnvelopeCodec.h"
#include "Base64.h"
#include "EnvelopeRecorder.h"
#include "EventId.h"

static SpikeConfig makeCfg() {
    return SpikeConfig{
        /*relativeThresholdDb=*/10.0f,
        /*absoluteFloorDb=*/70.0f,
        /*hysteresisDb=*/3.0f,
        /*minDurationMs=*/300u,
        /*armingMs=*/1000u,
        /*lingerMs=*/2500u,
    };
}

static int sig(SpikeSignal s) { return static_cast<int>(s); }

void setUp() {}
void tearDown() {}

// ---- SpikeDetector ----------------------------------------------------------

void test_no_spike_below_floor() {
    SpikeDetector d(makeCfg());
    SpikeEvent ev;
    // baseline 50, samples at 65 — above baseline+10 but below absolute floor 70.
    TEST_ASSERT_EQUAL_INT(sig(SpikeSignal::None), sig(d.update(65.0f, 50.0f, 0, ev)));
    TEST_ASSERT_FALSE(d.isSpiking());
}

void test_spike_emitted_with_peak_and_duration() {
    SpikeDetector d(makeCfg());
    SpikeEvent ev;
    float baseline = 55.0f;  // enter threshold = max(70, 65) = 70
    TEST_ASSERT_EQUAL_INT(sig(SpikeSignal::None), sig(d.update(80.0f, baseline, 1000, ev)));  // start
    TEST_ASSERT_TRUE(d.isSpiking());
    TEST_ASSERT_EQUAL_INT(sig(SpikeSignal::None), sig(d.update(90.0f, baseline, 1500, ev)));  // peak rises
    // drop below exit (70 - 3 = 67) -> begins lingering, not yet ended
    TEST_ASSERT_EQUAL_INT(sig(SpikeSignal::None), sig(d.update(60.0f, baseline, 2000, ev)));
    TEST_ASSERT_TRUE(d.isSpiking());
    // stays quiet past lingerMs (2500) -> finalizes, duration spans start->dip
    TEST_ASSERT_EQUAL_INT(sig(SpikeSignal::Ended), sig(d.update(60.0f, baseline, 4600, ev)));
    TEST_ASSERT_FALSE(d.isSpiking());
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 90.0f, ev.peakDb);
    TEST_ASSERT_EQUAL_UINT32(1000u, ev.durationMs);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 55.0f, ev.startBaselineDb);
}

void test_short_spike_discarded() {
    SpikeDetector d(makeCfg());
    SpikeEvent ev;
    TEST_ASSERT_EQUAL_INT(sig(SpikeSignal::None), sig(d.update(85.0f, 55.0f, 0, ev)));    // start at t=0
    // dips after only 100ms -> lingers, then finalizes below minDuration -> discarded
    TEST_ASSERT_EQUAL_INT(sig(SpikeSignal::None), sig(d.update(60.0f, 55.0f, 100, ev)));
    TEST_ASSERT_EQUAL_INT(sig(SpikeSignal::None), sig(d.update(60.0f, 55.0f, 2700, ev)));
    TEST_ASSERT_FALSE(d.isSpiking());
}

void test_relative_threshold_triggers_above_floor() {
    SpikeDetector d(makeCfg());
    SpikeEvent ev;
    // loud environment: baseline 75 -> enter threshold = 75+10 = 85
    TEST_ASSERT_EQUAL_INT(sig(SpikeSignal::None), sig(d.update(80.0f, 75.0f, 0, ev)));   // above floor, below baseline+10
    TEST_ASSERT_FALSE(d.isSpiking());
    TEST_ASSERT_EQUAL_INT(sig(SpikeSignal::None), sig(d.update(88.0f, 75.0f, 50, ev)));  // now clears 85 -> spike starts
    TEST_ASSERT_TRUE(d.isSpiking());
}

void test_detector_emits_started_after_arming() {
    SpikeDetector d(makeCfg());
    SpikeEvent ev;
    float b = 55.0f;  // enter threshold 70
    TEST_ASSERT_EQUAL_INT(sig(SpikeSignal::None), sig(d.update(80.0f, b, 0, ev)));     // start
    TEST_ASSERT_EQUAL_INT(sig(SpikeSignal::None), sig(d.update(82.0f, b, 500, ev)));   // before arming
    TEST_ASSERT_EQUAL_INT(sig(SpikeSignal::Started), sig(d.update(85.0f, b, 1000, ev))); // armed
    TEST_ASSERT_EQUAL_UINT32(0u, ev.startMs);  // onset carries the real spike start
    TEST_ASSERT_EQUAL_INT(sig(SpikeSignal::None), sig(d.update(86.0f, b, 1200, ev)));  // already armed
}

void test_detector_dip_within_linger_stays_one_event() {
    SpikeDetector d(makeCfg());  // lingerMs = 2500
    SpikeEvent ev;
    float b = 55.0f;  // enter 70, exit 67
    TEST_ASSERT_EQUAL_INT(sig(SpikeSignal::None), sig(d.update(80.0f, b, 0, ev)));      // start
    TEST_ASSERT_EQUAL_INT(sig(SpikeSignal::Started), sig(d.update(82.0f, b, 1000, ev))); // armed
    // brief dip -> lingering, event does not end
    TEST_ASSERT_EQUAL_INT(sig(SpikeSignal::None), sig(d.update(60.0f, b, 1200, ev)));
    TEST_ASSERT_TRUE(d.isSpiking());
    // re-crosses within lingerMs -> same event, no new onset
    TEST_ASSERT_EQUAL_INT(sig(SpikeSignal::None), sig(d.update(85.0f, b, 1500, ev)));
    TEST_ASSERT_TRUE(d.isSpiking());
    // dips again, then stays quiet past lingerMs -> finalizes once
    TEST_ASSERT_EQUAL_INT(sig(SpikeSignal::None), sig(d.update(60.0f, b, 5000, ev)));
    TEST_ASSERT_EQUAL_INT(sig(SpikeSignal::Ended), sig(d.update(60.0f, b, 7600, ev)));
    TEST_ASSERT_FALSE(d.isSpiking());
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 85.0f, ev.peakDb);  // peak from the re-cross retained
}

// ---- EnvelopeCodec ----------------------------------------------------------

void test_env_encode_scales_and_clamps() {
    TEST_ASSERT_EQUAL_UINT8(0u, envEncode(30.0f));    // floor of range
    TEST_ASSERT_EQUAL_UINT8(100u, envEncode(80.0f));  // (80-30)*2
    TEST_ASSERT_EQUAL_UINT8(0u, envEncode(20.0f));    // below range -> clamp low
    TEST_ASSERT_EQUAL_UINT8(255u, envEncode(200.0f)); // above range -> clamp high
}

void test_env_decode_inverts_encode() {
    TEST_ASSERT_FLOAT_WITHIN(0.25f, 67.9f, envDecode(envEncode(67.9f)));
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 80.0f, envDecode(envEncode(80.0f)));
}

void test_base64_encodes_bytes() {
    const uint8_t data[] = {0x00, 0x64, 0xFF};
    TEST_ASSERT_EQUAL_STRING("AGT/", base64Encode(data, 3).c_str());
}

// ---- EnvelopeRecorder -------------------------------------------------------

void test_recorder_maxhold_keeps_loudest_in_bin() {
    EnvelopeRecorder rec;  // 250 ms bins, 4 Hz
    rec.addSample(60.0f, 0);
    rec.addSample(85.0f, 100);  // loudest sample in bin 0
    rec.addSample(70.0f, 200);
    rec.addSample(55.0f, 250);  // crosses into bin 1 -> flushes bin 0
    TEST_ASSERT_EQUAL_UINT32(1u, rec.count());
    TEST_ASSERT_EQUAL_UINT8(envEncode(85.0f), rec.byteAt(0));
}

void test_recorder_snapshot_returns_window_with_t0() {
    EnvelopeRecorder rec;
    // One sample per 250 ms bin from t=0..30s (the bin at 30000 stays open).
    for (uint32_t t = 0; t <= 30000; t += 250) {
        rec.addSample(50.0f + t / 1000.0f, t);  // gentle ramp
    }
    EnvelopeWindow w;
    rec.snapshot(/*startMs=*/20000, /*nowMs=*/30000, w);
    TEST_ASSERT_EQUAL_INT32(-10000, w.t0Ms);   // first sample 10 s before start
    TEST_ASSERT_EQUAL_UINT16(4u, w.hz);
    // Bins 10000..29750 inclusive = 80 samples.
    TEST_ASSERT_EQUAL_UINT32(80u, w.count);
}

void test_recorder_snapshot_caps_window() {
    EnvelopeRecorder rec;
    for (uint32_t t = 0; t <= 200000; t += 250) rec.addSample(60.0f, t);
    EnvelopeWindow w;
    // [start-10s, now] = [40s,200s] = 160s, exceeds the 120s cap.
    rec.snapshot(/*startMs=*/50000, /*nowMs=*/200000, w);
    // Capped to the trailing 120 s -> 480 bins (120000/250).
    TEST_ASSERT_EQUAL_UINT32(480u, w.count);
}

// ---- EventId ----------------------------------------------------------------

void test_event_id_increments_sequence() {
    EventId gen("a1b2");
    TEST_ASSERT_EQUAL_STRING("a1b2-1", gen.next().c_str());
    TEST_ASSERT_EQUAL_STRING("a1b2-2", gen.next().c_str());
}

// ---- BackgroundLevel --------------------------------------------------------

void test_baseline_nan_until_first_sample() {
    BackgroundLevel bg(0.1f, 60000u);
    TEST_ASSERT_TRUE(isnan(bg.baseline()));
    bg.addSample(60.0f, false, 0);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 60.0f, bg.baseline());
}

void test_background_excludes_spikes() {
    BackgroundLevel bg(0.5f, 1000u);
    bg.addSample(50.0f, false, 0);
    bg.addSample(90.0f, true, 100);   // spike sample — excluded
    bg.addSample(52.0f, false, 200);
    TEST_ASSERT_TRUE(bg.reportReady(1000));
    BackgroundReport r = bg.takeReport(1000);
    TEST_ASSERT_EQUAL_UINT32(2u, r.count);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 51.0f, r.meanDb);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 50.0f, r.minDb);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 52.0f, r.maxDb);
}

void test_report_not_ready_before_interval() {
    BackgroundLevel bg(0.1f, 1000u);
    bg.addSample(50.0f, false, 0);
    TEST_ASSERT_FALSE(bg.reportReady(999));
    TEST_ASSERT_TRUE(bg.reportReady(1000));
}

void test_empty_window_reports_zero_count() {
    BackgroundLevel bg(0.1f, 1000u);
    bg.addSample(90.0f, true, 0);  // only spikes seen
    BackgroundReport r = bg.takeReport(1000);
    TEST_ASSERT_EQUAL_UINT32(0u, r.count);
    TEST_ASSERT_TRUE(isnan(r.meanDb));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_env_encode_scales_and_clamps);
    RUN_TEST(test_env_decode_inverts_encode);
    RUN_TEST(test_base64_encodes_bytes);
    RUN_TEST(test_recorder_maxhold_keeps_loudest_in_bin);
    RUN_TEST(test_recorder_snapshot_returns_window_with_t0);
    RUN_TEST(test_recorder_snapshot_caps_window);
    RUN_TEST(test_no_spike_below_floor);
    RUN_TEST(test_spike_emitted_with_peak_and_duration);
    RUN_TEST(test_short_spike_discarded);
    RUN_TEST(test_relative_threshold_triggers_above_floor);
    RUN_TEST(test_detector_emits_started_after_arming);
    RUN_TEST(test_detector_dip_within_linger_stays_one_event);
    RUN_TEST(test_event_id_increments_sequence);
    RUN_TEST(test_baseline_nan_until_first_sample);
    RUN_TEST(test_background_excludes_spikes);
    RUN_TEST(test_report_not_ready_before_interval);
    RUN_TEST(test_empty_window_reports_zero_count);
    return UNITY_END();
}
