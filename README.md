# DVMEGA HR3.27-MM Multimode Firmware

## Giving an old DVMEGA some new life!

It bothered me that the original DVMEGA was limited to three digital voice modes while newer hotspots could do so much more. So I decided to see what we could actually do with the original hardware.

After a whole lot of reverse engineering, programming, optimizing, flashing and testing, we managed to get **all six digital voice modes working on the original single-band UHF DVMEGA Raspberry Pi GPIO hotspot!**

And yes, that's still using the original ATmega328P and ADF7021. No hardware upgrades required.

| Mode | Original HR3.26 | HR3.28 |
|---|:---:|:---:|
| D-STAR | ✅ | ✅ |
| DMR simplex | ✅ | ✅ |
| YSF / C4FM | ✅ | ✅ |
| P25 Phase 1 | ❌ | ✅ |
| NXDN4800 | ❌ | ✅ |
| M17 | ❌ | ✅ |
| POCSAG paging (transmit only)¹ | ❌ | ✅ |
| D-STAR over the DV-RPTR host protocol¹ | ✅ | ✅ |

¹ Added after the six-mode release; see [Changes in this branch](#changes-in-this-branch).
The six-mode release had no POCSAG and dropped stock's DV-RPTR protocol.

> **The firmware identity has changed.** HR3.28 reports
> `MMDVM_HS-HR3.28 <date> DV-Mega FW by WG5EEK GitID #<commit>` in the
> MMDVM_HS form, instead of the release's
> `MMDVM_HS DVMEGA HR3.27-MM MULTIMODE HOST`. Pi-Star OS / MCP and
> MMDVMCal use this string to recognise the board for calibration; the
> old one was refused. Tools that match the old string need updating.
> See [Host compatibility](#host-compatibility).

**I've successfully tested transmit and receive voice over the air in all six modes using the standard MMDVMHost release image on WPSD.** This is the normal host-controlled firmware, not the restricted diagnostic build.

**Pi-Star OS / MCP is now tested and working too!** I tested all five modes available in MCP on the original DVMEGA. M17 is still included in the modem firmware, but wasn't tested with MCP because the installed host doesn't support it.

**Even better, WPSD has now incorporated our HR3.27-MM firmware into its own build!** If you're running an up-to-date version of WPSD with a supported single-band UHF GPIO DVMEGA, you can install the new firmware directly through WPSD's built-in modem firmware updater. No separate HEX download or manual command-line flashing is needed. A big thank you to the WPSD team for making this so easy for everyone!

### [Download the stable six-mode firmware](https://github.com/mjwgeek/DVMEGA-Multimode/releases/tag/hr3.27-mm-six-mode)

[Host compatibility](#host-compatibility) · [Installing on WPSD](#installing-on-wpsd) · [Images](#firmware-images) · [Development](#from-stock-firmware-to-six-mode-operation) · [Mode results](#what-worked-over-the-air) · [Voice headers and YSF profiles](docs/voice-framing.md) · [Build](#rebuild-and-verify) · [Recovery](docs/recovery.md)

## Host compatibility

I didn't want to make a special firmware that only works with WPSD. The idea was to keep the standard MMDVM protocol version 1 so the same HEX could work with other MMDVMHost-based hotspot software as well.

| Host environment | Status |
|---|---|
| [Pi-Star Classic](https://www.pistar.uk/) | Expected to work with compatible MMDVMHost builds; hardware testing pending. |
| [Pi-Star OS / MCP](https://www.pistar.uk/beta/) | Tested on the original UHF DVMEGA on December 3, 2026. All five available digital voice modes passed. |
| WPSD | Tested on the original UHF DVMEGA, including live TX and RX voice in all six modes. Firmware now included in WPSD's built-in updater. |

| Mode | Pi-Star Classic | Pi-Star OS / MCP | Tested WPSD build |
|---|---|---|---|
| D-STAR | Expected | Tested | Tested |
| DMR simplex | Expected | Tested | Tested |
| YSF / C4FM | Expected | Tested | Tested |
| P25 Phase 1 | Expected | Tested | Tested |
| NXDN4800 | Expected | Tested | Tested |
| M17 | Host support required | Not available in tested host build | Tested |
| POCSAG (transmit only) | Expected | Tested: pages received on a pager | Not tested |
| D-STAR over DV-RPTR | Not used | Not used | Not used |

MMDVMHost always speaks the MMDVM protocol, so these hosts never use
DV-RPTR. It is for host programs that speak stock's DV-RPTR protocol,
such as BlueDV, and has not yet been tested with one.

Classic Pi-Star still needs hardware testing. The MCP results, on the other hand, are from actual testing on my original DVMEGA, not just an assumption based on protocol compatibility. Different MMDVMHost versions may handle configuration packets, modem identification and mode capabilities differently. A dashboard may also restrict which modes it lets you select for a DVMEGA. M17 needs an M17-capable MMDVMHost build and an appropriate gateway for network use; the [Pi-Star OS package list](https://github.com/MW0MWZ/MMDVM_APK) does not list an M17 gateway. The modem firmware itself still includes M17. Since it already works on WPSD, I expect it would work with an M17-capable MCP host as well, but that has not been tested.

This branch's firmware identifies itself in the MMDVMHost startup log in the MMDVM_HS style, `MMDVM_HS-HR<version> <commit date> DV-Mega FW by WG5EEK GitID #<commit>`, with the date and Git ID of the commit it was built from. For example:

```text
MMDVM_HS-HR3.28 20261208 DV-Mega FW by WG5EEK GitID #59cbbae
```

The stable six-mode release identifies as `MMDVM_HS DVMEGA HR3.27-MM MULTIMODE HOST`. MMDVMCal did not recognise that string and refused the board; the `MMDVM_HS-` prefix is what MMDVMCal and Pi-Star MCP recognise as an MMDVM_HS hotspot. A DV-RPTR host still gets stock's `DV-MEGA R3.26A`. It does not start with the old `DVMEGA` prefix: some MMDVMHost versions use that prefix to select a shorter legacy frequency command rather than the usual hotspot command. See the [upstream MMDVM-Host source](https://github.com/g4klx/MMDVM-Host/blob/master/Modem.cpp). The release image was tested with both WPSD and Pi-Star OS / MCP; this branch's image so far with Pi-Star OS / MCP.

### Trying Pi-Star OS / MCP with an existing DVMEGA

Both the Raspberry Pi Zero 2 W and Pi 3 Model B are supported by [Pi-Star OS](https://github.com/MW0MWZ/Pi-Star_OS). I tested MCP on the Pi 3 with the original DVMEGA attached, using the SD-card swap approach from my Zero 2 W. D-STAR, DMR simplex, YSF/C4FM, P25 Phase 1 and NXDN4800 all passed. M17 was unavailable in the host and therefore not tested. No modem reflash is needed just to change the host operating system: the HR3.27-MM firmware lives on the ATmega328P, not on the SD card.

If you're trying this too, back up your hotspot configuration and shut down both Pis before moving the card. Check the new IP address if the dashboard doesn't appear at its old address. Select the original single-band UHF GPIO DVMEGA, turn duplex off, and check the modem settings.

| Setting | Starting point from my working WPSD setup |
|---|---|
| Modem | DVMEGA GPIO single UHF |
| Duplex | Off |
| UART | `/dev/ttyAMA0` or the appropriate GPIO UART alias |
| Baud rate | 115200 |
| TXInvert | 1 |
| RXInvert | 0 |
| RXOffset / TXOffset | +300 Hz on my board; adjust for your hardware |

Check the MMDVMHost startup log for the firmware identity (`MMDVM_HS-HR3.28 …` for this branch, `MMDVM_HS DVMEGA HR3.27-MM MULTIMODE HOST` for the release) and verify the modes individually. **Do not run Pi-Star MCP's modem firmware update during this compatibility test**, since that could replace the custom firmware. WPSD's integrated HR3.27-MM updater is a separate, supported installation option. Restore the original card's modem configuration before putting it back in its original hotspot.

The original GPIO autoreset bootloader is retained. The [flashing and recovery procedure](docs/recovery.md) uses the AVR Arduino/STK500 workflow that I verified on WPSD. Other distributions may package different reset wrappers or flashing tools.

## Installing on WPSD

If you already use WPSD, this is the easiest way to get the new firmware onto your DVMEGA:

1. Update WPSD to its latest release.
2. Make sure your modem is the original single-band UHF GPIO DVMEGA.
3. Use WPSD's built-in modem firmware update feature to install the DVMEGA multimode firmware (HR3.27-MM). Follow the updater's instructions and do not interrupt power during flashing.
4. Check the modem name and firmware identity after the update, then enable the digital modes you want to use in simplex operation.

The WPSD update makes the new firmware available to install; it doesn't mean the modem has already been reflashed simply because WPSD was updated. The manual HEX download below is still available for other host environments, development and recovery. Only flash firmware intended for your exact hardware. See the [recovery instructions](docs/recovery.md) if needed.

## Firmware images

For normal everyday hotspot use, you want the **Multimode Host** image. The bench image is included for anyone interested in how we tested the firmware, not for regular use.

[Download the stable six-mode HEX and checksum](https://github.com/mjwgeek/DVMEGA-Multimode/releases/tag/hr3.27-mm-six-mode).

| Image | Flash | Static SRAM | Behavior |
|---|---:|---:|---|
| [Multimode host HEX](artifacts/dvmega-hr3.27-mm-multimode-host.hex) | 27,678 B | 1,791 B | Standard MMDVMHost mode selection, scanning and transmit. Uses ordinary modem commands with no bench arm, fixed burst duration or per-burst frame cap. |
| [Multimode bench HEX](artifacts/dvmega-hr3.27-mm-multimode-bench.hex) | 28,092 B | 1,800 B | Archived six-mode diagnostic with a private transmit arm and a 3.1-second RF burst cap. |

Both are application-only HEX files for the original single-band UHF
board. I haven't tested the dual-band DVMEGA, so please don't assume this
will work on that board. The host image ends at `0x6C1D`, 1,868 bytes below the end of the
stock application range previously written and verified on the board.
The bootloader did not expose the fuses. The configured host timeout, normal
end-of-stream handling, queue flow control, and host and RF edge
watchdogs continue to apply. [SHA-256 checksums](artifacts/SHA256SUMS) ·
[Stock recovery instructions](docs/recovery.md)

## From stock firmware to six-mode operation

This all started with a pretty simple question: could we backport the newer MMDVM hotspot firmware to the original DVMEGA? With just 32 KB of flash and 2 KB of RAM, it wasn't going to be a simple recompile. Here is how we got there.

1. **Established stock recovery.** We identified the ATmega328P over the
   original GPIO autoreset jumper, read back the AVR, and compared the
   application against the non-Japan HR3.26 HEX. A physical stock restore
   wrote and verified all 29,546 application bytes. WPSD then detected
   HR3.26 again on the original UART.
2. **Ported the radio and modem paths to fit the AVR.** Stock disassembly
   guided the UHF GPIO and RF profiles. We kept one active RX decoder,
   one active TX encoder, shared queues and AVR program-memory tables.
   We tuned the mode profiles and checked bit output, TX/RX state changes,
   FIFO pacing and fault paths before full bench playback.
3. **Worked through receive and transmit one mode at a time.** We
   checked real handheld uplinks in WPSD, then used live network
   traffic or a controlled replay to test the downlink. DMR provided a
   known-good control from a stock BrandMeister TG 91 call. The custom
   firmware replayed it with clear audio, and a later bounded DMR build
   delivered clear audio from live WPSD traffic. P25 needed FIFO pacing
   and TX polarity corrections. YSF Wide and Narrow DN were verified
   separately, and Narrow DN needed its own TX polarity correction.
4. **Tested automatic switching on one combined image.** We enabled all
   six modes at once, set a 3-second WPSD RF hang, and isolated the voice
   gateways. I transmitted one mode at a time. WPSD logged
   each call and the modem returned to idle scanning after it. The P25
   retest used WPSD's radio-ID lookup override. D-STAR used a
   repeater-routed DV memory on the hotspot's module B.
5. **Installed the standard MMDVMHost build.** The new image kept
   the RF profiles from the combined bench and removed the diagnostic
   arm and fixed burst limits. After flash verification and a
   transmit-transport check with RF power commanded off, WPSD opened
   the modem with all six capabilities and ordinary transmit credits.
   The original Pi configuration was backed up before restoring the
   six RF modes and their network services.
6. **Confirmed live voice on the standard host image.** I tested all six modes over the air using normal MMDVMHost operation
   and confirmed voice in each mode, including M17 downlink audio.

[Chronological engineering log](docs/development-log.txt)

## What we left out and what we optimized

One thing I realized early on was that there was no reason to reserve a large buffer for every digital mode at once. It's a simplex hotspot, so it's only handling one voice mode at a time anyway. Why not reuse that memory?

The six-mode release leaves out **POCSAG paging, analog FM, AX.25 packet
radio and duplex operation**. Those features are outside the six-mode UHF
simplex port. This branch adds POCSAG transmit; analog FM, AX.25 and
duplex are still left out. See [Changes in this branch](#changes-in-this-branch). The installed stock HR3.26 image was preserved for recovery.

The DVMEGA cannot report **RSSI**. The ADF7021 gives its signal strength
only through serial readback on its SREAD pin, and that pin is not
connected to the ATmega328P: a probe that asked both radio chips for
their fixed silicon-revision word got no answer on any input pin. The
stock HR3.26 firmware never reads RSSI either, so the receivers send no
RSSI bytes.

The ATmega328P has 32 KiB of flash and 2 KiB of SRAM. To fit all six
modes alongside the original bootloader, we made these changes:

- The modem keeps **one active RX decoder and one active TX encoder**.
  Each uses shared storage sized for the largest mode. Switching modes
  reinitializes the active objects in place. [Shared modem state](firmware/modem.cpp)
- Modes reuse **one transmit FIFO**. The host image reserves up to
  560 bytes for P25 because its LDUs are larger and the tested host retains a
  credit in reserve. The other modes use their smaller queue limits
  within the same storage. [Shared FIFO](firmware/SerialRB.cpp)
- Large lookup tables live in **AVR program flash** via `PROGMEM`.
  Packing the upper nibbles of the DMR slot-type decode table reduced
  that table from 8 KiB to 5 KiB while preserving all 2,048 entries.
  [DMR slot-type tables](firmware/DMRSlotType.cpp)
- D-STAR calculates the **660 header interleave positions** as needed.
  RX and TX share the position generator, and a byte-for-byte loopback
  checked the resulting header and voice stream.
  [D-STAR framing tests](docs/voice-framing.md#d-star-dv)
- The AVR build uses **size optimization, link-time optimization and
  unused-section removal**. [Build rules](firmware/Makefile)

Here's the part I really like: **the six-mode release is 1,868 bytes smaller than the original three-mode firmware!**

The release's host HEX occupies **27,678 bytes of application flash**
and **1,791 bytes of static SRAM**. That leaves 257 bytes of SRAM before
runtime stack use. The flash image fits 1,868 bytes below the verified
HR3.26 application end. [Memory and validation details](docs/test-methods.md#standard-mmdvmhost-image)

## Changes in this branch

This branch, HR3.28, builds on the six-mode HR3.27-MM release. Its host
image identifies itself MMDVM_HS-style with the commit it was built from
(see [Host compatibility](#host-compatibility)).

- **POCSAG paging, transmit only** (mode 6, as MMDVM_HS). Pages go out
  on the POCSAG frequency from MMDVMHost, or on the TX frequency when the
  host sends none, as 1200 bit/s 2FSK with 4.5 kHz deviation. The modem
  then returns to the voice frequency. A paging frequency outside
  420-450 MHz disables only POCSAG. [POCSAG transmitter](firmware/POCSAGTX.h)
- **Separate RX and TX frequencies**, so MMDVMHost's `RXOffset` and
  `TXOffset` work. The release refused any SET_FREQ with RX and TX
  different, as stock does not.
- **MMDVMCal's BER tests**, as Pi-Star MCP runs them: D-STAR, DMR, YSF,
  P25 and NXDN. MMDVMCal's start-up states are accepted, and frequency
  steps are accepted while a test stream is received. Its transmit
  patterns and RSSI mode are not supported.
- **Stock HR3.26 behaviour the release had left out:**
  - the VHF chip's load-enable line (D12) and the other unused stock
    outputs are driven low, so a dual-band board's VHF chip ignores UHF
    register writes
  - the status LED patterns, and the A0 (TX) and A1 (RX) status pins
  - stock's lower DMR/YSF PA bias, here used for every 4FSK mode (DMR,
    YSF, P25, NXDN, M17)
  - the stock RF power command used by BlueDV
  - SET_CONFIG from MMDVMHost versions before mid-2020
  - the DV-RPTR host protocol, D-STAR only, as stock HR3.26 speaks it
- **Low receive gain.** The ADF7021 receives with AGC off, its lowest
  gain and the LNA in high-linearity mode (MMDVM_HS `AD7021_GAIN_LOW`),
  as a hotspot's radio is close and strong. This improved BER across
  every mode in MMDVMCal BER sweeps, against the stock automatic gain. A
  weak or distant signal may suffer. [Receive gain](firmware/adf_rx_plan.h)
- **No RSSI code.** The DVMEGA cannot read RSSI, so the unused hooks are
  gone.

The current host image is **29,922 bytes of flash** and **1,825 bytes of
static SRAM**, leaving 223 bytes for the stack. It ends at `0x74E1`,
376 bytes past the stock application range written and verified on the
original board, and 798 bytes below `0x7800`, where a 2 KiB bootloader
section would start.

Testing so far, on a dual-band GPIO DVMEGA under Pi-Star OS / MCP using
its UHF radio: MCP's auto calibration works; after it, with the low
receive gain, NXDN and P25 are clean, at roughly 0.5-1.2% BER; POCSAG
pages are received correctly on a pager. The native regression tests
cover each change. The archived HEX files in `artifacts/` are the stable release's, not builds of this
branch.

## What worked over the air

I didn't want to just compile some firmware and call it a success. I wanted to actually use it.

I confirmed end-to-end live voice on the **standard
MMDVMHost release image** in D-STAR, DMR simplex, YSF/C4FM, P25 Phase 1,
NXDN4800, and M17. The table records the earlier diagnostic runs.
WPSD supplied the combined-bench uplink durations and BER.

| Mode | Combined-bench handheld uplink | Diagnostic downlink observation |
|---|---|---|
| D-STAR | 8.6 s, 1.0% BER | Clear voice on the dedicated D-STAR bench |
| DMR simplex | 10.6 s, 0.4% BER | Clear TG 91 voice on the combined bench and on the dedicated live WPSD bench |
| YSF/C4FM | Wide V/D-1, 6.8 s, 0.6% BER | Audible Wide V/D-1 and clear corrected Narrow DN on dedicated YSF benches |
| P25 Phase 1 | 9.9 s, 2.8% BER | About one second of voice on the corrected P25 bench |
| NXDN4800 | 8.2 s, 2.2% BER | Confirmed downlink reception on the dedicated NXDN bench |
| M17 | CAN 0, 11.3 s, 0.9% BER | RX indication only during the bench replays |

For M17, we tried raw-frame replay, WPSD-regenerated frames, independently
encoded Codec2 speech, and a fresh handheld capture after a codeplug
change. The local Lyra decoder recovered a valid link setup and all 48
speech payloads from the reference stream. Codec2 decoded 1.92 seconds of
non-silent audio locally. On the physical bench, four separate bursts
totaled 10.13 seconds of modem-reported airtime and produced four RX
indications with no audio during those early tests. I later confirmed M17 downlink voice on the standard host image. It turns out the earlier silent receptions were caused by an issue in the Baofeng DM-32UV firmware, not the DVMEGA. Lyra (`donttellmeimcute`) fixed it in her [multimode firmware](https://github.com/donttellmeimcute/DM32-nxdn-p25), and M17 downlink audio was confirmed working. Thanks, Lyra! [Standard host voice validation](docs/test-methods.md#on-air-voice-validation)

## Voice headers and mode-specific tests

The [voice framing record](docs/voice-framing.md) walks through the
actual D-STAR DV header and EOT capture, DMR Voice LC and terminator
bursts, YSF FICH frames and deviation variants, P25 HDU/LDU/TDU pacing,
NXDN late entry and release, and M17 link setup and Codec2 stream
tests. It includes unsuccessful attempts alongside the confirmed
results. The [YSF FICH evidence](docs/evidence/ysf-fich.tsv) has the
retained encoded fields and CRC-validated classifications for the
Wide V/D-1 and Narrow DN tests. The attempted VW capture yielded no
decodable frames.

## Equipment and validation boundaries

### My testing setup

For anyone wondering what I used to test this, here's the hardware and software setup.

| Environment | What it established |
|---|---|
| Original UHF DVMEGA on a Raspberry Pi 3 Model B Rev 1.2, WPSD MMDVMHost `20261128_WPSD`, 115200 baud on `/dev/ttyAMA0` | Bootloader signature, application flash verification, real WPSD UART communications, mode scanning and the physical radio tests above |
| Original UHF DVMEGA on Raspberry Pi 3 Model B, Pi-Star OS / MCP (December 3, 2026) | All five available modes tested successfully: D-STAR, DMR simplex, YSF/C4FM, P25 Phase 1 and NXDN4800. M17 unavailable in the tested host. |
| My mode-capable handhelds, including a Baofeng DM-32UV with Lyra firmware for M17 | Live voice checks across all six modes. Bench tests used 438.800 MHz simplex with +300 Hz modem offsets. |
| TinySA Ultra+ with an antenna | Qualitative RF activity only. Absolute power, deviation and spectral emissions remain unmeasured. |
| Debian 13 x86-64 LXC, AVR-GCC 7.3.0, ASan/UBSan, simavr and the WPSD host under QEMU | Reproducible builds, 21 native regression targets, modeled register and latch transitions, host-loss recovery and offline Codec2 checks |

On the standard host image, the AVR simulation accepted an uninterrupted
10.855-second M17 sequence and observed one return to RX followed by a
PA-off register write. The actual modem accepted an equivalent
10.856-second sequence and returned to idle with RF power commanded off.
I separately confirmed live on-air voice in all six modes on
the standard host image, including M17 downlink audio. I haven't made calibrated RF power, deviation, spectral emissions or physical latch-edge timing measurements. I'm sharing what I've actually tested, not claiming that every aspect of the modem has been measured.
[On-board host-image validation](docs/test-methods.md#on-board-host-image-validation) · [On-air voice validation](docs/test-methods.md#on-air-voice-validation)

## WPSD observations after the flash

Repeated M17 calls on reflector module C appeared as incoming network
traffic in WPSD both before and after the new image was flashed. The logs
showed zero matching RF uplinks. I disabled M17 and M17
networking while investigating, and the calls stopped reaching the
hotspot.

One unfinished M17 log entry still held the red TX badge after M17 was
disabled, including in a private browser tab. We reproduced the server
parser behavior, archived and cleared the active log, and installed a
local dashboard patch that ignores unfinished calls from a previous
host process, disabled modes and expired calls.
[Dashboard diagnosis and patch](docs/test-methods.md#stale-tx-dashboard-badge-and-local-fix)

During testing, WPSD's dashboard showed `dvmpis` instead of the actual
firmware name. The WPSD developers fixed this upstream, and I've confirmed
that the dashboard now shows the correct modem name. Thanks to the WPSD
team for taking care of this!

The six-mode release identifies itself in the MMDVMHost startup log as
`MMDVM_HS DVMEGA HR3.27-MM MULTIMODE HOST`; this branch's builds identify
as `MMDVM_HS-HR3.28 …` (see [Host compatibility](#host-compatibility)).
[Post-flash observations](docs/test-methods.md#post-flash-wpsd-observations)

## Rebuild and verify

For anyone who wants to experiment with the source or compile the firmware themselves, here's how to reproduce the release. The comparisons below hold at the release tag, `hr3.27-mm-six-mode`; this branch builds a different image.

Use AVR-GCC 7.3.0 and its accompanying AVR binutils. With the Arduino AVR
toolchain in `PATH`:

```sh
make -C firmware multimode-host
cmp firmware/multimode-host.hex artifacts/dvmega-hr3.27-mm-multimode-host.hex

make -C firmware multimode-bench-compile
avr-objcopy -O ihex -R .eeprom firmware/multimode-bench-compile.elf rebuilt-bench.hex
cmp rebuilt-bench.hex artifacts/dvmega-hr3.27-mm-multimode-bench.hex

(cd artifacts && sha256sum -c SHA256SUMS)
```

Both archived HEX files were rebuilt byte for byte from the repository
source. For a compiler outside `PATH`, pass `AVR_PREFIX=/path/to/bin/avr-`
to make and use that toolchain's `avr-objcopy`. The `physical-candidate`
and `physical-shadow` targets are compile-only.
[Native regression commands](docs/test-methods.md#standard-mmdvmhost-image)

- [Modem protocol, shared state and mode selection](firmware/modem.cpp)
- [Idle receive scanner](firmware/scan.h)
- [ADF7021 mode profiles](firmware/adf_rx_plan.cpp)
- [Physical RF transport and watchdogs](firmware/physical_candidate.cpp)
- [Stock HR3.26 recovery](docs/recovery.md)
- [Combined diagnostic results](docs/bench-validation.txt)

## Acknowledgments

I'd especially like to thank **Lyra (`donttellmeimcute`)** for her excellent work on the DM-32UV. Her modified Baofeng DM-32UV
firmware made this over-the-air multimode testing possible. We used the
Lyra-equipped handheld in the bench work and used her project's M17
frame decoder for the offline link-setup and speech-payload checks.
[Lyra's DM32-nxdn-p25 firmware on GitHub](https://github.com/donttellmeimcute/DM32-nxdn-p25)

I'd also like to thank the WPSD team for incorporating our multimode firmware into their built-in updater and fixing the modem name display. It's great to see this project become so much easier for other DVMEGA owners to install.

I'd also like to thank the original DVMEGA, MMDVM and MMDVM_HS developers. Without their work, projects like this wouldn't be possible.

The DVMEGA modem code is based on MMDVM_HS. The source retains upstream
copyright and license notices. [GPL license](firmware/LICENCE)

## Final thoughts

One of my favorite things about amateur radio is seeing what we can do with hardware that already exists. Just because it's older doesn't mean it's obsolete. We managed to double the number of digital voice modes and make the firmware smaller in the process. Not bad for a little 8-bit processor with 2 KB of RAM!

Hopefully this gives some of those older DVMEGA boards sitting in drawers a reason to come back out. Now that WPSD and MCP have both passed hardware testing, classic Pi-Star is next on my compatibility list. If you try this on any of these hosts, I'd love to hear how it works. Feel free to open an issue with your results.

## Support development

I enjoy working on amateur radio software and firmware projects and sharing them with the ham community. If you find this useful and would like to support my continued development, contributions are always appreciated, but never expected or required.

[![Support me on Ko-fi](https://ko-fi.com/img/githubbutton_sm.svg)](https://ko-fi.com/mjwgeek)

## Other amateur radio projects

- [PocketCHIRP](https://pocketchirp.com) — Android amateur radio programming software.
- [USRP2M17-Selector](https://github.com/mjwgeek/USRP2M17-Selector) — Web-based M17 reflector and module selection.
- [My other GitHub projects](https://github.com/mjwgeek).

73 de WG5EEK
