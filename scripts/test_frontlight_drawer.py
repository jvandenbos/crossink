"""Compile the actual drawer edit handlers against a fake clock, lamp and SD save."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
source = (root / "src/activities/util/FrontlightPanelActivity.cpp").read_text()


def method(name):
    start = source.index("FrontlightPanelActivity::" + name + "(")
    return source[source.rindex("\n", 0, start) + 1:source.index("\n}", start) + 2]


fixture = r"""
#include <cassert>
#include <cstdint>
uint32_t now = 0;
uint32_t millis() { return now; }
struct Settings { uint8_t frontlightBrightness=60, frontlightWarmth=50, frontlightOn=0;
  bool screenInverted=false, disableReaderTouchscreen=false;
} SETTINGS, card;
struct { int writes=0; void persistGlobalSettings() { card=SETTINGS; ++writes; } } activityManager;
struct {
  bool lit=false;
  bool isOn() const {return lit;}
  void setOn(bool on) {lit=on;}
  uint8_t level=60;
  uint8_t brightness() const {return level;}
  void setBrightness(int v) {if(v)level=v;else lit=false;}
  void setWarmth(int) {}
} Frontlight;
struct Activity {void onExit() {}};
struct FrontlightPanelActivity : Activity {
  int brightness=60, warmth=50;
  bool observedLightOn=false, lightEditPending=false;
  bool initialInversion=false, initialTouchscreenDisabled=false, previousTouchscreenRecoveryOverride=false;
  uint32_t lastLightEditMs=0;
  struct {void setReaderTouchscreenOverride(bool){} void setTouchscreenRecoveryOverride(bool){} } mappedInput;
  void requestUpdate() {}
  bool commitLightEdit();
  void noteLightEdit();
  void toggleLight();
  void applyBrightness(uint8_t);
  void adjustBrightness(int);
  void adjustWarmth(int);
  void onExit();
  void poll();
};
"""
fixture += "\n".join(method(n) for n in (
    "noteLightEdit", "commitLightEdit", "toggleLight", "applyBrightness", "adjustBrightness", "adjustWarmth", "onExit"
))
fixture += "\n" + method("loop").split("  if (optionPopup")[0].replace("::loop()", "::poll()") + "}\n"
fixture += r"""
int main() {
  FrontlightPanelActivity drawer;
  drawer.toggleLight();
  assert(card.frontlightOn && activityManager.writes==1); // reset before dismissal
  drawer.adjustBrightness(-5);
  now=120;
  drawer.adjustBrightness(2);
  now=519;
  drawer.poll();
  assert(activityManager.writes==1);
  now=520;
  drawer.poll();
  assert(activityManager.writes==2 && card.frontlightBrightness==57);
  drawer.adjustWarmth(5);
  Frontlight.setOn(false); // Quick Lock cuts output before a timeout exits the drawer
  drawer.onExit();
  assert(card.frontlightOn && card.frontlightWarmth==55 && activityManager.writes==3);
  drawer.onExit();
  assert(activityManager.writes==3);
  Frontlight.setOn(card.frontlightOn);
  drawer.toggleLight();
  assert(!card.frontlightOn && activityManager.writes==4); // intentional off survives
  drawer.adjustBrightness(1);
  assert(card.frontlightOn && card.frontlightBrightness==58 && activityManager.writes==5);
  drawer.adjustBrightness(-100);
  assert(!card.frontlightOn && card.frontlightBrightness==58);
  drawer.toggleLight();
  assert(card.frontlightOn && drawer.brightness==58);
}
"""
with tempfile.TemporaryDirectory() as tmp:
    binary = Path(tmp) / "test"
    subprocess.run(["c++", "-std=c++17", "-x", "c++", "-", "-o", binary],
                   input=fixture, text=True, check=True)
    subprocess.run([binary], check=True)
print("PASS: switch, reset, coalesced slider writes, Quick Lock, timeout and explicit off")
