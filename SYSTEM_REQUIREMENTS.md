# Fellwater · Windows system requirements

These are **provisional targets for 0.8.0** in Development Editor game mode.
Both assume the same scene quality, 100% render scale, Nanite, hardware
ray-traced sun shadows, volumetric lighting and TAA. The minimum target
uses a 1080p display. Neither target changes the game's settings.

These targets count rendered frames with frame generation off. The optional
[upscaling and Reflex settings](README.md#upscaling-frame-generation-and-reflex)
require a standalone DX12 session with the corresponding local plugins.
The tested RTX 3080 supports DLSS Super Resolution, Reflex and AMD FSR 3.1.6
upscaling and frame generation through the AMD 4.1.2 plugin. It cannot run
NVIDIA DLSS frame generation or the AMD ML models.

| Component | Minimum target | Recommended target |
| --- | --- | --- |
| Display and frame rate | 1920 × 1080, about 30 FPS | 2560 × 1440, about 60 FPS |
| Windows | Windows 10 22H2, 64-bit | Windows 11, 64-bit |
| Desktop CPU | Core i5-12400F or Ryzen 5 5600 | Core i5-14600KF or Ryzen 7 7700 |
| System memory | 16 GB | 32 GB |
| Desktop GPU | GeForce RTX 3060 12 GB | GeForce RTX 4070 Ti SUPER 16 GB |
| Project and cache space | 30 GB free on an SSD | 50 GB free on an NVMe SSD |

Use a current stable driver with DirectX 12, Shader Model 6.6 atomics for
Nanite and hardware DXR support. A keyboard and mouse or an XInput gamepad
can control the game. The GPU models are performance estimates. The VRAM
figures identify those models and do not define a hard launch threshold.

## Windows playtest

The [packaged demo](README.md#windows-playtest) includes the game runtime
and graphics plugins. Use Windows x64 and a DX12 GPU with current drivers.
The performance figures below come from development sessions.

## Running from source

Install Unreal Engine 5.9 and its Windows prerequisites separately. The
[Play launcher](Play%20Fellwater.cmd) uses the prebuilt Win64 editor modules.
The Windows launchers also use .NET Framework 4.8 with WPF. The cache is
local to the machine and can be prepared before the first game session.
See [Open and play](README.md#open-and-play) for shader and asset preparation.
On a 16 GB machine, close the editor and memory-intensive applications before
running either launcher. Extra memory helps during compilation and map changes.

The project directory measured about 14.3 GiB with local development files,
including 6.5 GiB of content. The disk budgets allow for cache growth and
temporary files. Unreal's shared Zen cache may be on a different drive.
Engine installation space is additional.

## Evidence and remaining checks

The measured PC ran Windows 11, a Core i5-14600KF, 16 GB of RAM and an
RTX 3080 10 GB. Earlier native 1440p samples averaged 57.8 FPS at the
valley wall, 52.1 FPS at the chapel trailhead and 47.0 FPS on the wooded
Hearth ascent. The four uncapped Blackwater walks averaged 55.62–72.93 FPS.
See `Saved/Logs/WeatherPlay.log`, `Saved/Logs/GlassPlay.log` and
`Saved/Profiling/BlackwaterOpen.csv` on the development PC.

During the first 60 FPS capped forest review the game process peaked at
5,438 MiB of resident memory. Dedicated GPU memory sampled every two seconds
reached 4,442 MiB. These are process measurements for one short route.
Allow additional space for Windows, the driver, compilation and other maps.

The latest native 1440p review with the prepared cache and 60 FPS cap
measured 1,331 frames in 22.847 s across the three completed walks, or
58.26 FPS overall. Section averages were 55.75, 58.88 and 59.76 FPS.
The lowest section 1% low was 49.08 FPS. Ridge timed out near the end
and is excluded. See [the route notes](ROADMAP.md#blackwater-wood).

The recommended GPU allows headroom for the climb and dense foliage.
Neither proposed configuration has been tested end to end. Validate the
forest walk, Hearth climb, valley storm and chapel fight on both targets.
Record resolution, settings, driver, average FPS, 1% lows, peak RAM and
VRAM, and separate cold and warm loading times before publishing final
requirements. Recheck storage and performance on a packaged build.

The [UE hardware specifications](https://dev.epicgames.com/documentation/en-us/unreal-engine/hardware-and-software-specifications-for-unreal-engine)
and [hardware ray tracing guide](https://dev.epicgames.com/documentation/en-us/unreal-engine/hardware-ray-tracing-in-unreal-engine)
describe the platform features. The [Tom's Hardware GPU comparison](https://www.tomshardware.com/reviews/gpu-hierarchy,4388.html)
informed the GPU estimates. All Fellwater frame rates above come from the project logs.
