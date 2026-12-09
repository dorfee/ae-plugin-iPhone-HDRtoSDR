# iPhone HDR to SDR for After Effects

Converts the colour of iPhone HDR video (HLG, BT.2020) to standard SDR Rec.709 inside After Effects. It is a single effect: no OCIO, no ACES, no LUTs, no pre-conversion in another app.

It is made for the classic **unmanaged** workflow (Project Settings → Color → Working Color Space = **None**). In that mode After Effects shows iPhone HDR clips flat and washed out, because the pixels are still HLG-encoded. Drop this effect on the clip and you get a properly tone-mapped Rec.709 image.

## Comparison

![Comparison: left without the effect, right with iPhone HDR to SDR](docs/comparison.png)

*Same iPhone HDR frame. Left: without the effect. Right: with **iPhone HDR to SDR** (default settings).*

## Features

- **ITU-R BT.2446 Method A** tone mapping: the broadcast-standard HDR → SDR curve, the same algorithm as `tonemapping=bt.2446a` in FFmpeg/libplacebo
- Correct HLG decoding: the BT.2100 inverse OETF plus OOTF, with system gamma derived from the peak luminance
- BT.2020 → BT.709 gamut conversion with hue-preserving compression, so no hard channel clipping
- Alternative **Clip** mode (BT.2408): 203 nit HDR reference white = 100 % SDR, highlights clipped
- 8, 16 and 32 bpc (SmartFX), multithreaded rendering
- Rec.709 (BT.1886, gamma 2.4), sRGB or gamma 2.2 output

## Parameters

| Parameter | Default | Description |
|---|---|---|
| Tone Mapping | BT.2446 Method A | `Clip (203 nit = 100%)` gives a brighter, punchier image that hard-clips highlights |
| Input Decode | BT.2020 (as decoded) | Switch to `Fix BT.709 matrix decode` if skin tones look green or magenta |
| HDR Peak (nits) | 1000 | Nominal HLG peak luminance (iPhone: 1000) |
| Exposure (stops) | 0 | Applied before tone mapping |
| Saturation | 1.00 | Applied after the conversion to Rec.709 |
| Output | Rec.709 (BT.1886 2.4) | Use sRGB or gamma 2.2 for web/screen targets if preferred |

## Quick start

1. Copy `iPhoneHDRtoSDR.aex` to
   `C:\Program Files\Adobe\Adobe After Effects <version>\Support Files\Plug-ins\`
   and restart After Effects.
2. Project Settings → Color: **Working Color Space = None**, **Bit Depth = 16 or 32 bits per channel** (8 bpc causes banding).

   ![After Effects Project Settings: Color Engine Adobe color managed, 32 bpc, Working Color Space None](docs/project-settings.png)

   *Project settings used for the comparison above: Working Color Space = None, 32 bpc (float).*

3. Apply **Effect → Color Correction → iPhone HDR to SDR** to the iPhone clip. Put it first in the effect stack.
4. Render and tag the output as Rec.709.

> **Tip:** iPhone video uses a variable frame rate. Conform it to a constant frame rate (e.g. 30 fps) before editing to avoid audio drift.

## Building from source

Requirements:

- Windows, Visual Studio 2022 with the C++ workload
- [Adobe After Effects SDK](https://developer.adobe.com/after-effects/). It is not included in this repository: download it from Adobe and unpack it, for example to `C:\AE_SDK\SDK`.

```powershell
.\build.ps1                          # -> dist\iPhoneHDRtoSDR.aex
.\build.ps1 -AeSdk D:\path\to\SDK    # custom SDK location
.\build.ps1 -Install                 # also copy to Common Files\Adobe\Plug-ins\7.0\MediaCore (admin)
```

The colour math lives in `src/HdrToSdrMath.h`, with no After Effects dependency. `tests/math_check.cpp` prints reference values for grey and colour patches.

## How it works

```
HLG R'G'B' (BT.2020)
  → [optional BT.709→BT.2020 decode-matrix fix]
  → HLG inverse OETF → OOTF (display light, peak Lw)
  → exposure
  → BT.2446 Method A tone mapping (or BT.2408 clip)
  → BT.2020 → BT.709 primaries, hue-preserving gamut fit, saturation
  → BT.1886 / sRGB / gamma 2.2 encoding
```

Implemented from the ITU-R specifications: BT.2100 (HLG), BT.2408 (reference white), BT.2446 (Method A).

## Limitations

- HLG input only. PQ (HDR10) sources are not supported yet.
- Dolby Vision dynamic metadata is ignored; the HLG base layer is used, as in most editors.
- Windows build only for now. The code is portable, but there is no macOS project yet.

---

Not affiliated with Apple or Adobe. iPhone and After Effects are trademarks of their respective owners.
