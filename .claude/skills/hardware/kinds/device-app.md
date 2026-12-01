# Apps that talk to a device

For a desktop or mobile app (Qt, Electron, native) that drives hardware over
serial, USB, HID, BLE or a network.

1. Put the protocol behind one interface with a fake device, so most tests
   run without hardware. Record real device traffic once and replay it.
2. The fake and the firmware share one protocol definition (a header, a
   schema or a generated file), checked in CI so they can't drift.
3. UI changes get a screenshot in the PR; use `/visual-refine` for marked-up
   feedback. For Qt and QML, the Qt skills plugin's review and test skills
   help if installed.
4. Handle the device going away: unplug, timeout, wrong firmware version.
   Each gets a test against the fake.
5. Bench check: the app against the real device for the changed flow.
