# The Controller stays awake while USB power is present

The core asks for Sleep once the Idle Timeout passes with no Pedal activity, but the sketch declines while the USB port has power, and the core asks again on every tick. So the Controller only Sleeps on battery. Once USB is unplugged, it Sleeps at the next tick if the Idle Timeout has already passed.

Sleep is System OFF, which drops the USB serial port. The Configurator talks to the Controller over that port, so sleeping while plugged in would cut it off mid-edit with no way to wake it except stepping on the Pedal. On USB power the battery is charging anyway, so staying awake costs nothing that matters.

We considered treating configuration commands as activity that resets the Idle Timeout. That keeps the port open only while someone is typing commands, and a Configurator that polls `STATUS` would keep the Controller awake forever over BLE too (ticket 09). Deciding by power source is simpler and matches why Sleep exists: to save the battery.

## Consequences

- Testing Sleep on hardware, and measuring idle current, needs the USB cable unplugged (power from the battery).
- The core does not know about USB: declining is the board's choice through `ControllerOutput::requestSleep()`, so other boards can make their own.
