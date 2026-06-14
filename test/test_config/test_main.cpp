#include <unity.h>
#include "NodeConfig.h"

static NodeConfig goodConfig() {
    return NodeConfig{
        /*calOffsetDb=*/-10.8f,
        /*adcFullscaleV=*/3.2f,
        /*emaAlpha=*/0.01f,
        /*reportMs=*/60000u,
        /*spikeRelDb=*/10.0f,
        /*spikeFloorDb=*/70.0f,
        /*spikeHystDb=*/3.0f,
        /*spikeMinMs=*/300u,
        /*spikeArmingMs=*/1000u,
        /*spikeLingerMs=*/2500u,
    };
}

void setUp() {}
void tearDown() {}

void test_valid_config_passes() {
    TEST_ASSERT_TRUE(validateConfig(goodConfig()));
}

void test_out_of_range_fails_validation() {
    NodeConfig c = goodConfig();
    c.spikeFloorDb = 200.0f;  // > 130
    TEST_ASSERT_FALSE(validateConfig(c));

    c = goodConfig();
    c.reportMs = 100u;  // < 1000
    TEST_ASSERT_FALSE(validateConfig(c));

    c = goodConfig();
    c.emaAlpha = 5.0f;  // > 1.0
    TEST_ASSERT_FALSE(validateConfig(c));
}

void test_clamp_pulls_into_bounds() {
    NodeConfig c = goodConfig();
    c.spikeFloorDb = 200.0f;  // -> 130
    c.reportMs = 100u;        // -> 1000
    c.calOffsetDb = -999.0f;  // -> -50
    clampConfig(c);
    TEST_ASSERT_TRUE(validateConfig(c));
    TEST_ASSERT_FLOAT_WITHIN(0.01f, nodecfg::kSpikeFloorMax, c.spikeFloorDb);
    TEST_ASSERT_EQUAL_UINT32(nodecfg::kReportMsMin, c.reportMs);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, nodecfg::kCalOffsetMin, c.calOffsetDb);
}

void test_clamp_leaves_valid_config_unchanged() {
    NodeConfig c = goodConfig();
    clampConfig(c);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, -10.8f, c.calOffsetDb);
    TEST_ASSERT_EQUAL_UINT32(60000u, c.reportMs);
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_valid_config_passes);
    RUN_TEST(test_out_of_range_fails_validation);
    RUN_TEST(test_clamp_pulls_into_bounds);
    RUN_TEST(test_clamp_leaves_valid_config_unchanged);
    return UNITY_END();
}
