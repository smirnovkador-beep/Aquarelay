# Hardware integration — provisional

## Known and unknown

The owner reports three pumps and working basic pump control. ESP32 and HW-517 modules are part of the project. The number of installed driver modules, actual GPIO assignment, exact pump models, voltage/current ratings and sensors have not been verified for this release.

| Item | This release |
|---|---|
| Controller family | Original ESP32/WROOM family; verify actual board before selecting the target |
| Pump count requested | 3 |
| P1 / P2 / P3 GPIO | **Proposed**: 23 / 25 / 26 |
| Driver trigger polarity | **Assumed** active HIGH; verify on actual HW-517 |
| Fourth channel | Disabled (`-1`) |
| Pump voltage / startup current | Unknown; read the pump specifications |
| Supplies | Must match each pump and total/starting load; not specified here |
| Sensors | None configured |
| Physical power-off | Must be accessible; no hardware emergency-stop circuit is implemented by this code |

## Control connections

| ESP32 connection | Destination |
|---|---|
| GPIO23 (proposed) | HW-517 #1 TRIG/PWM |
| GPIO25 (proposed) | HW-517 #2 TRIG/PWM |
| GPIO26 (proposed) | HW-517 #3 TRIG/PWM |
| GND | Each driver signal GND; common reference with its non-isolated supply return |

Use the markings and specifications on the actual module to identify supply and load terminals. Do not infer terminal order from this document or from a different seller's photo. Each pump connects to its driver's **load output**, while its rated DC supply feeds the driver's **power input**. Pump current must not pass through an ESP32 GPIO, a signal jumper or an unsuitable breadboard rail.

Keep separate positive supply rails separate when pumps need different voltages. The ESP32 may remain USB-powered; this document does not authorize connecting a 12 V pump supply to any ESP32 pin.

For a suitable DC motor/pump circuit requiring an external flyback diode, it is placed across the load with the cathode (striped end) toward the positive terminal. Select the diode for the actual load and switching conditions; no diode current rating is assumed here. Check whether the specific pump contains electronics and what its manufacturer requires. No PWM speed control is used in this release.

Before boot/while resetting, firmware cannot guarantee a GPIO level. Check the HW-517 input bias and add a suitable hardware pull-down for active-HIGH switching if required by the actual circuit. Software stop cannot interrupt a failed-short power transistor.

## Functional block diagram

This is a connection concept, **not** a verified terminal-by-terminal installation drawing. Each supply block means a correctly rated source for its corresponding load; supplies may be shared only if their electrical requirements allow it.

```mermaid
flowchart TD
  UI["Phone dashboard"] -->|Wi-Fi| ESP["ESP32"]
  ESP -->|GPIO23 proposed| D1["Driver 1"]
  ESP -->|GPIO25 proposed| D2["Driver 2"]
  ESP -->|GPIO26 proposed| D3["Driver 3"]
  S1["Rated DC supply P1"] --> D1
  S2["Rated DC supply P2"] --> D2
  S3["Rated DC supply P3"] --> D3
  D1 --> P1["Pump 1"]
  D2 --> P2["Pump 2"]
  D3 --> P3["Pump 3"]
```

All control-reference/ground connections described in the table are required but omitted from this high-level diagram. Switching and protection details need the actual module schematic.

## Water circuit

Concept: floor collection → free-oil/sediment separation → appropriate filtration → reuse tank → a suitable washing stage. Filters and an oil separator are passive hydraulic components unless separately actuated; the firmware does not claim to measure their performance.

The timed P1/P2/P3 sequence is a configurable demonstration. Assigning a pump to each hydraulic task requires confirming tank placement, priming, inlet/outlet levels and flow paths. Running pumps in a fixed sequence is not automatic proof that the water is treated, suitable for reuse, safe to spray or compliant with any standard.
