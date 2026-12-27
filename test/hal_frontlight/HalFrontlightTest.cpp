#include <HalFrontlight.h>
#include <gtest/gtest.h>

TEST(HalFrontlight, ProbesBeforeCheckingI2cPresenceAndRestoresSavedLevels) {
  auto light = Frontlight;
  frontlight_test::begun = false;
  frontlight_test::detected = true;
  light.begin(73, 42, true);
  EXPECT_TRUE(light.present());
  EXPECT_EQ(frontlight_test::brightness, 73);
  EXPECT_EQ(frontlight_test::warmth, 42);
  light.setOn(false);
  EXPECT_EQ(frontlight_test::brightness, 0);
  light.setOn(true);
  EXPECT_EQ(frontlight_test::brightness, 73);
}

TEST(HalFrontlight, AbsentControllerDoesNotApplyBrightness) {
  auto light = Frontlight;
  frontlight_test::begun = false;
  frontlight_test::detected = false;
  frontlight_test::brightness = 0;
  light.begin(73, 42, true);
  EXPECT_FALSE(light.present());
  EXPECT_EQ(frontlight_test::brightness, 0);
}

TEST(HalFrontlight, ZeroTurnsOffAndRemembersLastPositiveLevelAcrossRestart) {
  auto light = Frontlight;
  frontlight_test::detected = true;
  light.begin(20, 38, true);
  light.setBrightness(0);
  EXPECT_FALSE(light.isOn());
  EXPECT_EQ(frontlight_test::brightness, 0);
  EXPECT_EQ(light.brightness(), 20);
  light.begin(light.brightness(), light.warmth(), light.isOn());
  EXPECT_FALSE(light.isOn());
  light.setOn(true);
  EXPECT_EQ(frontlight_test::brightness, 20);
  EXPECT_EQ(light.warmth(), 38);
}

TEST(HalFrontlight, LegacyZeroStartsDarkAndNextToggleProvidesLight) {
  auto light = Frontlight;
  frontlight_test::detected = true;
  light.begin(0, 44, true);
  EXPECT_FALSE(light.isOn());
  EXPECT_EQ(frontlight_test::brightness, 0);
  light.setOn(true);
  EXPECT_TRUE(light.isOn());
  EXPECT_EQ(frontlight_test::brightness, 1);
}
