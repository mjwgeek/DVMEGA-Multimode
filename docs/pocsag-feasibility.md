# Experimental POCSAG 1200 feasibility

The stable HR3.27-MM release and main branch are unchanged. This branch
is a software-only experiment, not a flashable seven-mode firmware.

## Initial result (December 3, 2026)

The compact TX component follows the existing MMDVM_HS POCSAG TX framing:
72 bytes of alternating preamble (576 bits minimum), optional TX delay,
68-byte batches supplied by MMDVMHost, MSB-first output and credit-based
flow control. It reuses the existing SerialRB rather than allocating
another 1000-byte FIFO or a 200-byte staging array. It can only own the
FIFO while the other TX encoders are inactive.

Native ASan/UBSan tests passed with an independently assembled sync/idle
batch, multiple batches, single-byte servicing, insufficient bit space,
malformed lengths, full FIFO, and a fresh burst with delay and cap checks.
These test the byte/bit transport, not BCH encoding of a real message or
RF modulation. The isolated AVR-GCC 7.3.0 probe compiled with LTO:
962 bytes program, 643 bytes static SRAM, including a 560-byte shared
FIFO, a 68-byte probe input buffer and mock I/O. The encoder object itself
was 12 bytes on AVR. These results are from the isolated test harness
using a copy of the compatible SerialRB implementation, not a linked
seven-mode build or a measurement of incremental flash usage.

Reproduce on this branch:

```sh
make -C firmware pocsag-native
make -C firmware pocsag-avr-probe
```

Set AVR_PREFIX to the Arduino AVR-GCC 7.3.0 toolchain as needed. Never flash
the sizing probe.

## Required before integration or RF tests

- Match protocol-1 POCSAG mode 6, enable bit 0x20, data command 0x50,
  status credit field, TX level at SET_CONFIG payload offset 17 and
  optional POCSAG TX frequency at SET_FREQ payload offsets 10–13 against
  the actual host builds. Check legacy packets and reject unsupported
  frequencies without changing the active state.
- Allocate the encoder in the existing TX union, no additional FIFO.
  Do not add mode 6 to the RX scanner: POCSAG is TX-only in MMDVM_HS.
  Verify mode selection, host credit semantics, abort and return to
  scanning, including POCSAG-only configurations.
- Adapt the upstream ADF7021 POCSAG 1200 2FSK profile to the stock
  DVMEGA PLL and data-interface routing. Verify bit polarity and timing,
  nominal 4.5 kHz deviation, separate paging-frequency selection and
  restoration of the voice frequency. The existing physical path assumes
  all modes except D-STAR are 4FSK, so it must explicitly treat POCSAG
  as 2FSK. Do not simply send paging data using a voice-mode profile.
- Validate paging-frequency tuning and PA-off shutdown in simulation,
  including host loss, queue starvation, interrupted packets and RF
  clock loss. Keep existing safeguards. Re-run all six-mode regressions.
- Build the complete candidate with the pinned AVR toolchain and confirm
  the application is within the verified 29,546-byte stock write range.
  Check stack high-water usage; 257 bytes of static headroom is not
  automatically safe runtime stack space.
- Test a real generated paging message with an independent decoder.
  A pager is not required: an RTL-SDR and multimon-ng can receive
  POCSAG1200. Use authorized test frequencies and appropriate RF setup.
  Check symbol rate, deviation, polarity, message decode and return to
  voice-mode scanning. No on-air success claim until verified.

Upstream references:
[MMDVM_HS POCSAGTX.cpp](https://github.com/juribeparada/MMDVM_HS/blob/master/POCSAGTX.cpp),
[SerialPort.cpp](https://github.com/juribeparada/MMDVM_HS/blob/master/SerialPort.cpp),
[ADF7021.cpp](https://github.com/juribeparada/MMDVM_HS/blob/master/ADF7021.cpp).
