# Rights of the files in the Windows package

Audit of 23 December 2026 (issue 257, `SUIVI_PHASES_RIXE.md` sections 226, 229, 230 and 232). It describes the Shipping package
`FRAYSHIFT-shipping-a82fb4c-win64.zip` (32 files, SHA-256
`00eaff26db4d3bc4fe7bd29f5b07bac8756e209f4d645bda4ca5400598fb2d13`) and Unreal Engine 5.8, CL 58902052.
This is an engineering record of what was read, not legal advice. The final package must be checked again.
Section 6 gives the differences of the private Shipping package of 26 December 2026.

- **Settled**: the source was read and permits distribution in a free Windows game, with the conditions given.
- **Open**: something was not read or not proven.
- **Settled** (E): settled by the Unreal Engine EULA, under the conditions of section 5.
- "Texts" means that `Tools/release/collect_third_party_licences.py` puts the licence in `licences/third-party/`.

## 1. Files of the package

"Same" means the file has the SHA-256 of the file supplied in `C:/UE_5.8/Engine`.

| File | Version | Origin | Conditions | Evidence read | State |
|---|---|---|---|---|---|
| `fps.exe` (launcher) | 5.8 | Epic Games; not signed | Unreal Engine EULA | EULA, section 5 | **Settled** (E) |
| `fps/Binaries/Win64/fps-Win64-Shipping.exe` | 5.8, code `a82fb4c` | RIXE code, Epic engine, linked libraries (section 2); not signed | PolyForm Noncommercial for original RIXE code; Unreal EULA; section 2 | `LICENSE`; linker file; EULA, section 5 | **Not distributable**: this older program links six plugin modules. **Settled** (E) from code `fe2c13c`, section 5 |
| `fps-Windows.pak`, `.ucas`, `.utoc` | code `a82fb4c` | Project and engine content (section 4) | Unreal EULA; CC BY-NC 4.0; PolyForm Noncommercial | Package audit, section 4; EULA, section 5 | **Settled** (E) |
| `global.ucas`, `global.utoc` | 5.8 | Written by the Unreal cook | Unreal EULA | EULA, section 5 | **Settled** (E) |
| `StagedBuild_fps.ini` | none | Written by the Unreal packaging | Unreal EULA | EULA, section 5 | **Settled** (E) |
| `TessellationTable.bin`, `invisible.cur` | none | Epic Games; same | Unreal EULA | EULA, section 5 | **Settled** (E) |
| `LastResort.ttf`, `LastResort.tps` | none | Unicode, Inc. / Apple; same | Whole licence kept with the font | Unicode EULA, unicode.org; text supplied by Epic | **Settled** |
| `D3D12Core.dll` | 1.618.5 | Microsoft Agility SDK; signed; same | Distributable code: game with its own functionality, user terms at least as protective, Windows only | Licence supplied by Epic; NuGet page of Microsoft.Direct3D.D3D12 1.618.5: "redistributable runtime". The separate file list named by the licence was not found | **Settled** in substance |
| `d3d12SDKLayers.dll` | 1.618.5 | Microsoft Agility SDK; signed; same | Debug layer, not needed by players | Removed by `make_release.ps1`, refused by the ZIP check (PR 404) | **Settled**: not in the next package |
| `DirectML.dll` | 1.15.4 | Microsoft; signed; same | May be distributed in applications and games on Windows and Xbox | `DirectML_v1.15.4.license`, section 1(a) | **Settled** |
| `dbghelp.dll` | 10.0.25291.1000 | Microsoft Windows SDK; signed; same | Unmodified, with an application | <https://learn.microsoft.com/en-us/legal/windows-sdk/redist> names the file | **Settled** |
| `xaudio2_9redist.dll` | 1.0.0.1 | Microsoft XAudio2 redistributable; signed; same | Distributable code, as for the Agility SDK | Licence of NuGet Microsoft.XAudio2.Redist; [Microsoft guide](https://learn.microsoft.com/en-us/windows/win32/xaudio2/xaudio2-redistributable) names the file. NuGet version of this file not identified | **Settled** in substance |
| `vc_redist.x64.exe`, `vc_redist.arm64.exe` | 14.50.35719.0 | Microsoft Visual C++; signed; same | Unmodified, by a **licensed Visual Studio user**. The installer's own terms forbid it: the right comes only from the Visual Studio terms | Visual Studio 2022 and 2026 redistribution lists; the v14 runtime is common to Visual Studio 2017 to 2026, so 14.50 is allowed with 2022. Terms of both installers read (x64: section 6); Visual Studio 2022 Community terms read | **Settled** for an individual or a small organisation (section 5) |
| `msquic.dll` | 2.2.0 | Microsoft; signed; same | MIT: keep the text | Text supplied by Epic | **Settled** |
| `onnxruntime.dll` | 1.24.1 build 20260304 | Microsoft; signed; same | MIT, and notices of its components | Texts supplied by Epic | **Settled** |
| `GFSDK_Aftermath_Lib.x64.dll` | 2.26.0, SDK 2025.5.0 | NVIDIA; signed; same | Object code in an application with its own functionality, used only by it; keep notices; user terms consistent with the licence; no implied endorsement. No limit on noncommercial use found | [SDK licence of 22 July 2019 and Aftermath supplement of 30 October 2019](https://docs.nvidia.com/nsight-aftermath/CopyrightAndLicenses/index.html); the supplement allows the `.dll`. The licence file inside the SDK download was not read | **Settled** in substance |
| `libogg_64.dll`, `libvorbis_64.dll`, `libvorbisfile_64.dll` | none in the files | Xiph.Org, built by Epic; signed; same | BSD: keep the text | Texts supplied by Epic | **Settled** |
| `tbb12.dll`, `tbbmalloc.dll` | 2022.3.0 | Intel oneTBB, built by Epic; signed; same | Apache 2.0: keep the text | Text supplied by Epic | **Settled** |
| `licences/*`, `NOTICES.txt`, `README_FIRST.txt` | `a82fb4c` | RIXE | Project documents | Repository files | **Settled** |

This package was made before PR 404 was merged, so it does not hold `licences/third-party/`. The next one must.

## 2. Libraries linked into the game program

The linker file of the Shipping program names 54 libraries. All have their texts, except where the terms are Epic's.
Versions are those of the engine folders; "–" means that none is stated there. Texts were read in
`Engine/Source/ThirdParty/Licenses` or beside the library.

| Library files | Version | Origin | Licence and conditions | State |
|---|---|---|---|---|
| `oo2net`, `oo2core`, `binka_ue_decode`, `radaudio_decoder`, `uejpeg` | – | Epic Games Tools | Unreal EULA | **Settled** (E) |
| `XInput`, `d3d11`, `d3d12`, `dinput8`, `dsound`, `dxgi`, `dxguid`, `xapobase` | – | Microsoft Windows SDK | Import and helper libraries; text supplied | **Settled** |
| `DirectML` | 1.15.4 | Microsoft | As `DirectML.dll` | **Settled** |
| `msquic` | 2.2.0 | Microsoft | MIT | **Settled** |
| `GFSDK_Aftermath_Lib.x64` | 2025.5 | NVIDIA | As the DLL | **Settled** in substance |
| `nvapi64` | 615 | NVIDIA | MIT | **Settled** |
| `amd_ags_x64_2017_MD` | – | AMD | MIT | **Settled** |
| `igdext64` | – | Intel | MIT | **Settled** |
| `tbb12`, `tbbmalloc` | 2022.3.0 | Intel | Apache 2.0 | **Settled** |
| `libittnotify` | – | Intel | BSD | **Settled** |
| `libogg`, `libvorbis`, `libvorbisfile` | – | Xiph.Org | BSD | **Settled** |
| `opus`, `opus_sse41`, `speex_resampler` | – | Xiph.Org | BSD | **Settled** |
| `draco` | – | Google | Apache 2.0 | **Settled** |
| `libwebm`, `libvpx` | –, 1.14.1 | WebM project | BSD | **Settled** |
| `BLAKE3` | 1.3.1 | BLAKE3 team | CC0 or Apache 2.0 | **Settled** |
| `freetype` | 2.14.1 | FreeType project | FreeType licence: credit it | **Settled** |
| `harfbuzz` | 2.4.0 | HarfBuzz | MIT style | **Settled** |
| `icu` | 64.1 | Unicode, Inc. | ICU licence | **Settled** |
| `Imath` | 3.2.2 | Academy Software Foundation | BSD | **Settled** |
| `Iex`, `IlmThread`, `OpenEXR`, `OpenEXRCore`, `OpenEXRUtil` | 3.4.3 | Academy Software Foundation | BSD | **Settled** |
| `openjph` | 0.24 | OpenJPH | BSD | **Settled** |
| `tiff` | – | libtiff | libtiff licence | **Settled** |
| `MikkTSpace` | – | Morten S. Mikkelsen | zlib | **Settled** |
| `oapv` | – | OpenAPV | BSD | **Settled** |
| `libcrypto`, `libssl` | 1.1.1t | OpenSSL | OpenSSL and SSLeay: credit them | **Settled** |
| `libpng` | 1.6.44 | libpng | libpng licence | **Settled** |
| `libcurl` | 8.15.0 | curl | curl licence | **Settled** |
| `nghttp2` | 1.64.0 | nghttp2 | MIT | **Settled** |
| `turbojpeg-static` | 3.0.0 | libjpeg-turbo | BSD and IJG: credit it | **Settled** |
| `libpas` | – | Apple | BSD | **Settled** |
| `zlibstatic` | 1.3 | zlib | zlib | **Settled** |
| `websockets_static` | 3.0.0 | libwebsockets, modified by Epic | LGPL 2.1 with an exception for static linking: say that it is used, give the text and the changes | **Settled** with the note below |

**libwebsockets: yes, Epic changed the sources.** Epic publishes them at
<https://github.com/EpicGames/ThirdParty/tree/master/libwebsockets-3.0>: the original import `868e8853`, then
`c406c951` "UE4 modifications" (7 files), `059e1bcc` and `76ae91be`. The library of Unreal 5.8 agrees with `c406c951`
and not with the latest one; an exact match is not proven. No text of the library was found in the Shipping program,
and the linker drops unused code, so it is very probably not distributed at all (no linker map to prove it). The
notice, the licence and the link to Epic's changes are kept as a precaution.

## 3. Third-party code and data inside engine modules

These parts have no library file, so no tool can prove that the list is complete. It comes from the `.tps`
descriptors and licence headers of the engine. It lists what the engine modules can hold; a part may be unused.

| Part | Version | Origin | Licence and conditions | State |
|---|---|---|---|---|
| Roboto, Droid Sans | – | Google | Apache 2.0 | **Settled** |
| Noto | – | Google | SIL Open Font License 1.1: keep the text, never sell the font alone | **Settled** |
| Animation Compression Library, Realtime Math, sjson-cpp | – | Nicholas Frechette and others | MIT | **Settled** |
| LZ4, CityHash | – | Yann Collet; Google | BSD; MIT | **Settled** |
| pm4-bitap, JavaScriptCore big integers | – | WebKit and others | BSD | **Settled** |
| Eigen | 3.4.0 | Eigen project, modified by Epic | MPL 2.0: tell players where the source of these files is, changes included | **Settled**: the files changed by Epic are in `licences/third-party/eigen.txt` |
| `WaitingQueue` | – | Dmitry Vyukov, in the Epic engine | MPL 2.0, as above | **Settled**, same file |
| Geometric Tools, geometry3Sharp, geometry3cpp, Clipper2, xatlas, voro++, Recast | – | Their authors | Boost, BSD, MIT, zlib | **Settled** |
| fTetWild | – | Yixin Hu, modified by Epic | MPL 2.0. Its messages are absent from the Shipping program: very probably not distributed | **Settled** with that note |
| Rendering code and shaders (with SMAA and ShaderFastLibs) | – | Their authors | Apache 2.0, BSD, MIT | **Settled** |
| RtAudio, PFFFT, SQLite, FastXML | – | Their authors | MIT style, BSD, public domain | **Settled** |
| Intel Open Image Denoise weights | 2.3 | Intel | Apache 2.0 | **Settled** |
| ufbx | – | Samuli Raivio | MIT | **Settled** |
| Geometric Tools functions, FAAArrayQueue | – | David Eberly; Pedro Ramalhete, Andreia Correia | Boost; BSD | **Settled** |
| webgl-noise | – | Ashima Arts, Stefan Gustavson | MIT, read on its GitHub page | **Settled** |
| Small extracts without a licence text of their own: FXAA, GPU skin cache, HMD distortion, AES, CRC, FNV, random numbers, half floats, colour maps and others | – | NVIDIA, Microsoft, Oculus and others, through Epic | Public domain, CC0, or an agreement made with Epic: nothing to copy, the right comes through Epic | **Settled** (E) |

## 4. Content of the game

Checked with `ASSET_PROVENANCE_MANIFEST.json` and `Tools/release/audit_pak_provenance.py`.

| Content | Count | Origin | Conditions | Evidence | State |
|---|---|---|---|---|---|
| Epic examples, unchanged | 134 packages | Unreal Engine templates | Unreal EULA | Same SHA as the engine files | **Settled** (E) |
| Epic examples, modified | 26 packages | Templates changed by RIXE | Unreal EULA | Manifest | **Settled** (E) |
| Original RIXE artwork | 75 packages | RIXE | CC BY-NC 4.0 | Manifest | **Settled** |
| Original RIXE software assets | 31 packages | RIXE | PolyForm Noncommercial | Manifest | **Settled** |
| Engine and plugin content | the other packages | Unreal Engine, 181 plugins | Unreal EULA | No Fab or marketplace path | **Settled** (E) |
| Generated shader files | 8 | Unreal cook | Unreal EULA | Listed by the audit | **Settled** (E) |

The audit of the package found 0 blocked and 0 unlisted project package. In the repository at `ddca56e`, `Content/`
has 588 files and the manifest 586: no missing file and no different SHA. The two others are text files of the Epic
templates, `Lvl_FirstPerson.ini` and `Lvl_ArenaShooter.ini`, which are not packages.

## 5. Answers of 23 December 2026, conditions and what stays open

The owner asked for the texts to be read for them. Claude read them; this is not legal advice.

**Unreal Engine EULA.** Read in a browser: [edition 22](https://www.unrealengine.com/eula/unreal) of 30 October 2026
and [edition 23](https://www.unrealengine.com/eula/unrealengine) of 10 December 2026. An engine version stays under the
edition supplied with it. Which one was accepted for 5.8 on this PC was not checked; both give the same answers here.

| Question | Answer |
|---|---|
| Free, noncommercial distribution of the packaged game | Allowed, without royalty while the game earns nothing. Epic's code must be in object code, as an inseparable part of the game |
| Epic examples, changed or not | Allowed |
| Notices | Epic's two credit sentences: already in `PLAYER_NOTICE.txt` |
| User terms | Players may use Epic's technology only inside the game, and the terms must disclaim warranties and liability about it. **Added** to `PLAYER_NOTICE.txt` and `TERMS_OF_USE.md` |
| PolyForm Noncommercial and CC BY-NC for RIXE's own work | Accepted: they do not put Epic's technology under other terms |
| libwebsockets (LGPL) | Supplied by Epic inside the engine; third-party parts keep their own terms |
| Developer and Editor code | May **not** be distributed with a game, even linked. See below |

**Visual C++.** The Visual Studio 2022 Community terms let an individual make and distribute their own applications,
with the files of Microsoft's redistribution list. An organisation must be small (at most 250 PCs or users, less than
1 million US dollars a year, 5 Visual Studio users). User terms must protect Microsoft's files: in `PLAYER_NOTICE.txt`.

**MPL files.** Players must be able to get the changed sources easily. The Unreal source needs an Epic account, so the
package now carries the changed files themselves: `Memory.h`, `Macros.h`, `SparseMatrix.h` and `WaitingQueue.h`.

**Six plugin modules: settled on 24 December 2026.** The Shipping program of `a82fb4c` links six modules of
`Plugins/Developer` and `Plugins/Editor`: `AnimationSharing`, `NamingTokens`, `NamingTokensUI`, `UObjectPlugin`,
`FacialAnimation` and `ConsoleVariablesEditorRuntime`. Epic declares them as runtime modules, but the EULA speaks of
Developer and Editor folders without excluding plugins. `fps.uproject` now keeps these plugins, and those that bring
them back, in the editor only. The linker file of the Shipping program of `fe2c13c` names no module of a Developer or
Editor folder, and Draco is no longer linked. `collect_third_party_licences.py` stops a Shipping package that links one.

**Never publish a Development program.** It also links 19 Developer and Editor modules of the engine and four debugging
plugins. The public pre-releases v0.1.0-test.1 to test.9 were such builds. On 24 December 2026 the owner decided to replace
them: the Shipping pre-release v0.1.0-test.10 is public and the nine others were withdrawn from download.

**Facts only the owner can confirm**

- They are an adult: **confirmed** by the owner.
- They work as an individual or a small organisation, and no export sanction applies to them.
- The game stays free: any income changes the answers above.

**Optional, for Epic**: which published commit is the 5.8 Windows library of libwebsockets built from?

## 6. Shipping package of 26 December 2026

Private ZIP `FRAYSHIFT-shipping-721ac62-win64.zip` (85 files, SHA-256
`5711bfbce90c78099fa0a406d64b0a501301a9a7b9b49bae0e224505dc5f8310`). It is not published. It holds the licence texts of
`licences/third-party/` and no longer holds `d3d12SDKLayers.dll`.

**Content.** The audit is now conclusive (exit 0, `PACKAGE_PROVENANCE_CHECK.md`): 330 project packages, 0 blocked and
0 absent from the manifest.

| Content | Packages | Conditions |
|---|---|---|
| Epic examples, unchanged | 134 | Unreal EULA |
| Epic examples, modified | 26 | Unreal EULA |
| Original RIXE artwork | 139 | CC BY-NC 4.0 |
| Original RIXE software assets | 31 | PolyForm Noncommercial |

In the repository at `c913e74`, `Content/` has 652 files and the manifest 650: each package has its entry. The two others
are the text files `Lvl_FirstPerson.ini` and `Lvl_ArenaShooter.ini`.

**Visual C++ installer, x64.** It holds only the link <https://aka.ms/VCRedistLicense>, which leads to
[Microsoft's terms of the Visual C++ v14 redistributable and runtime](https://visualstudio.microsoft.com/license-terms/vs2026-ga-visualcpp-v14-redist-runtime/),
updated on 1 October 2025. Sections 1 to 4 were read on 26 December 2026. They let anyone install and use it, and
section 4 (e, f) forbids distributing it or supplying it with an application. The game may carry it only through the
Visual Studio terms of section 5, by the person licensed for Visual Studio who builds the game.

**Visual C++ installer, ARM64.** The game is Win64 only and its launcher asks for the x64 file. The next package leaves
`vc_redist.arm64.exe` out, and the ZIP check refuses it. The ZIP of `721ac62` still holds it, so it does not pass the
current check and must be rebuilt before any publication.

**`fps.exe`.** It is Epic's launcher, copied without a change by the packaging: its version information names Epic, which
is correct. The game program `fps-Win64-Shipping.exe` names FRAYSHIFT and its copyright, but its `CompanyName` field still
says `Epic Games, Inc.`, because `Config/DefaultGame.ini` sets no company name. The name to show is a choice of the owner.

**NVIDIA Aftermath.** The SDK folder of the engine holds no licence file; its `.tps` descriptor names NVIDIA's web page as
the terms. Epic also supplies an older NVIDIA SDK licence, which allows object code inside an application and asks not to
use NVIDIA's name to promote the game. The licence file of the original SDK download is still not read.
