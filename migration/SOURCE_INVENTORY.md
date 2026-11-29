# Phase 1 source inventory and compatibility ledger

Companion to [MIGRATION_PROGRESS.md](MIGRATION_PROGRESS.md). The reference for the full client port is C++ at `f799b4f5261d82b36e64f1984f9527d305ec0f79`. Phase 1 covers writing the sources and tracing production callers. Compilation and runtime comparison follow after the source phase.

From the checkout root, with Git and Python 3.9 or later:

```powershell
python migration/source_inventory.py
python migration/source_inventory.py --paths --modules
```

The first command reads the pinned superproject tree and its `.gitmodules`. The second prints the classification of each tracked blob and counts locally available shared and Telegram submodules at their gitlink SHAs. Missing module objects are reported as unavailable. No checkout state or build outputs enter the counts.

## Reconciliation and scope

| Pinned source bucket | Files | Treatment |
|---|---:|---|
| Application implementation candidates | 1,564 | Tracked non-test implementations, excluding the explicit buckets below. Includes app logic, first-party object libraries, Qt-heavy UI, glue and helpers. |
| Explicit Qt/OS integration | 87 | 73 under `platform`, 9 OS-suffixed or Objective-C files in `_other`, 2 Objective-C media files and 3 WebAuthn scanners. |
| Runtime diagnostics | 3 | `logs.cpp`, `core/crash_reports.cpp`, `core/crash_report_window.cpp`. |
| Conditional Win7 probe shim | 1 | `_other/win7_probe_api_stubs.cpp`, gated by `DESKTOP_APP_WIN7_PROBE`. |
| **Tracker implementation baseline** | **1,655** | Sum of the four rows above. |
| Test implementations / headers | 132 / 99 | Tracker test naming rules. Include tests and probes used for verification in their own work estimates. |
| Other headers / other tracked inputs | 1,728 / 227 | Headers can contain behavior. Other inputs include styles, schemas, fixtures and generator inputs. |
| Runtime code outside `SourceFiles` | 41 | 37 QRhi shaders and four JavaScript files, one each for the bot webview shell, picker, HTML export and rich export. |

There are **1,695 identified tracked runtime implementation candidates across these buckets** when the probe shim is budgeted separately (1,655 − 1 + 41). Keep 1,655 for direct comparisons to the existing tracker. The script prints every subsystem using the tracker convention of grouping by the first directory, including `ui` (219), `history` (150), `boxes` (126), `info` (116), `data` (107), `iv` (74), `media` (73), `wallet` (67), `mtproto` (35), `tgw` (32) and `gram` (7).

Pinned manifests anchor the classification:

- `Telegram/CMakeLists.txt` and `Telegram/cmake/td_{ui,iv,mtproto,export,lang,gram,tde2e,webauthn}.cmake` declare the app and in-tree object libraries. Their original C++ is already counted by directory. Some sources are shared with tests. `td_gram.cmake` declares both the runtime object library and `td_gram_test`. Updaters, packer and widget helpers have distinct build roles and are grouped under `_other`.
- `Telegram/cmake/qrhi_shaders.cmake` consumes the shader sources and generates QSB payloads. The `bot_webview_shell.qrc`, `picker.qrc`, `export.qrc` and `export_rich.qrc` manifests under `Telegram/Resources/qrc/telegram` reference the four JavaScript files. HTML/CSS, packaging metadata under `lib/xdg`, resources, tooling and evidence fixtures remain separate inputs.
- `Telegram/cmake/td_scheme.cmake`, `td_lang.cmake`, `td_ui.cmake` and the `generate_*` helpers describe TL, language, style, phone-number, model, MIDL, D-Bus and other generation paths. Track schema, generator and emitted interfaces under their owning subsystem. Build-directory outputs add zero tracked files and their behavior still needs coverage.

The inventory assumes application-tree ownership for estimation. Per-file provenance, imported or adapted code such as Stripe-related files, generated content checked into the tree, CMake option reachability and other Qt use need review. A directory total combines platforms and configurations and is a volume measure. Template-heavy headers, event lifecycles, binary formats and platform-specific code can dominate the work even in small directories.

### Pinned libraries and dependency boundaries

| Gitlink group | Pinned contents and estimation treatment |
|---|---|
| 12 `Telegram/lib_*` links | Shared desktop-app libraries included by `Telegram/CMakeLists.txt`. Non-test native implementation candidates by library are UI 147, base 90, WebRTC 18, spellcheck 16, Lottie 15, CRL 14, webview 14, storage 12, QR 1, TL 1, RPL 0 and translate 0, for **328**. RPL alone has 29 non-test headers. Count these as separate candidate work packages pending target and ownership review. |
| 4 Telegram organization links | `tgcalls`, `twidget`, `widget-sandbox`, `nova-safe` have 131, 188, 118 and 1 non-test native implementation candidates respectively. They also have 0, 225, 50 and 700 tracked Rust blobs respectively. These trees can contain vendored code, reusable engines, tools or tests. Estimate the selected client paths and their bindings after reviewing the module manifests. |
| 5 other desktop-app links | `Telegram/codegen` (26 native candidates) and `cmake` (8) belong to tooling. `ThirdParty/libprisma` (6), `cmark-gfm` (41) and `MicroTeX` (89) need shared/fork provenance and target review. |
| 18 external-upstream namespace links | Examples include GSL, FFmpeg-adjacent dependencies such as xxHash and LZ4, and Qt integration dependencies such as fcitx5-qt. Keep them out of the authored-file denominator and track used API, feature configuration and replacement decisions. Qt and system libraries also have dependencies outside the gitlinks. |

Gitlink classification follows the pinned URL namespace. The module counts are extension and path inventories of those Git trees. They do not resolve nested dependencies, licensing, dependency patches, or source selection per target. No grand total mixes those counts into the application baseline.

## Compatibility ledger

Static findings from a review of merged changes through `a8ba328` (#28). Original paths refer to the pinned base. Source corrections and runtime verification are tracked separately.

| Class | Reference and comparison | Remaining decision or check |
|---|---|---|
| Source corrected, runtime check pending | In `data_replies_list.cpp` and `data_saved_sublist.cpp`, C++ sums the two skipped counts and the unsigned list size, then narrows to `int` for publication. #22 (`7cf6bed`) initially saturated this conversion. The shared `replies_list.rs` edit now keeps the low 32 bits, matching the pinned C++20 conversion even when the sum is `INT_MAX + 1`. | Run the added edit regression and compare count publication in both client paths at the boundary. |
| Transcription trial duration | Rust preserves the low 32 bits when converting configured seconds to milliseconds. The original signed C++ product is undefined outside the representable range. | Compare trial-duration limits at runtime for in-range values. |
| Group call update boundaries | The participant logic widens version comparisons and makes overflow explicit in activity-clock and counter arithmetic. The corresponding signed C++ overflow has no defined result. | Compare queue transitions and expiry in the supported range on the compiled client. |
| Streaming queue boundaries | For a short final part Rust compares the checked sum of offset and length against the file size. An overflowing sum cannot match. The priority counter wraps on overflow. | Compare queue order, repeated requests and empty final parts at runtime. |
| Streaming quality buffer deadline | Rust saturates the four-second buffer deadline at the signed 64-bit limit. The original addition can overflow at that boundary. | Compare switching near the end of a video. |
| Local audio track peaks | A stale peak buffer with a zero sampling interval yields zero instead of dividing by zero. Min and max follow every successful append, including before a later read or allocation failure. | Compare lookup during looping, reuse after reload, and interrupted decoding. |
| Scene item and brush geometry | Drag distance uses 64-bit arithmetic and out-of-range floating-point casts saturate. For an inverted brush slider range Rust returns the top position and full size. The native mouse path required ordered endpoints. | Compare drag thresholds, rotations and brush slider extremes with production style dimensions. |
| Scene text layout | Out-of-range floating-point conversions saturate in Rust. Unknown style or alignment tags can select fallback branches. Production callers use defined enum values. | Check multiline backgrounds, alignments and font scaling in the Qt editor. |
| Single media preview aspect ratio | Intermediate dimension products use 64-bit arithmetic. The original signed 32-bit products could overflow on large dimensions. | Compare portrait and landscape previews at the width and height limits. |
| Mini App download history | Restored baseline list counts and completed-entry filtering. Qt 5.1 field extraction supplies the same short-read behavior, trailing bytes are ignored, and IDs advance for entries read before a later group rejection. | Source comparison and 13 synthetic cases checked. Linked round trips with Qt remain pending. |
| Audio trim timestamps | Rust explicitly wraps packet end and timestamp arithmetic on signed overflow. | Compare packets spanning either trim boundary and independent missing PTS or DTS. |
| Playback controls and PiP | Playback control time calculations define a zero-frequency fallback. Out-of-range float conversions and invalid seek inputs have defined Rust results. | Compare chapter boundaries and drag-to-seek in both player views. |
| Streaming file seek and duration | A byte seek whose signed addition would overflow returns -1. An excessive positive duration is rejected before adding one. | Compare seek at file boundaries and unknown stream durations. |
| Editor scene duration and message geometry | Rust explicitly wraps signed duration overflow and saturates out-of-range message geometry and float-to-integer conversions. | Check clip trim endpoints and odd frame dimensions at different device pixel ratios. |
| Editor location coordinates | Coordinate display uses Rust integer casts for degree, minute and second fields. NaN yields zero and out-of-range values saturate where the C++ conversion was undefined. | Compare geographic endpoints, rounding at sixty seconds and both hemispheres. |
| Editor link label width | The fixed-width deduction saturates for values outside the original C++ conversion or subtraction range. | Check narrow labels and wrapping at the 0.4 scaling threshold. |
| Editor audio waveform indices | Converting extreme floating sample positions to integers saturates before clamping to the waveform bounds. The corresponding out-of-range C++ conversion was undefined. | Compare waveforms at partial slot boundaries, including the last visible sample. |
| Pixel buffer bounds | The crop scan returns an empty rectangle for an invalid or unrepresentable pixel layout. Valid external images need no padding after their last pixel. | Compare crops for transparent images, single pixels at each edge and rows with stride padding. |
| Editor animation duration cap | For a nonzero cap below 1,000 ms Rust returns that cap. Such bounds violate the original C++ clamp precondition. Attachment preparation uses no cap and story export uses 60,000 ms. | Compare the one-second floor and the story limit in exported animations. |
| Photo enhancement | Failed ARGB32 conversion during LUT preparation returns an invalid LUT where the original scan could dereference a null row. Tile area and histogram counters use pointer-sized unsigned integers. | Compare output pixels and alpha for odd sizes, clipped histograms and transparent samples. |
| Video transcode geometry | Qt clips the crop and supplies SafeRound for downscaling and the byte estimate. The existing fast-start file scan runs after metadata eligibility. | Negative input duration yields zero and the half-frame cutoff saturates beyond the defined C++ range. Compiled ABI and real encoder output remain unverified. |
| Animated clip timing | At signed time overflow Rust saturates the GIF auto-pause deadline and wraps the idle wake deadline and pause difference. | Compare the 200 ms pause boundary and resume after a video pause. |
| Playback timestamp boundary | The strict comparison against the previous position plus the sample frequency uses a widened sum in Rust. At the signed 64-bit limit the original C++ addition can overflow. | Exercise seek, buffering and disabled animations and compare notification order at runtime. |
| Existing remote attachment precondition | In the pinned file-dialog path, nonempty remote content is passed to PrepareMediaFromImage with a null QImage, while the callee requires a non-null image. This path is preserved in the port. | Compare the original and ported handling with a synthetic remote-file selection when runtime testing starts. |
| Previously undefined attachment inputs | The C++ slowmode photo option calls `files.front()` on an empty list. Rust returns false. Thumbnail aspect-ratio checks use 64-bit intermediate products where large signed C++ products could overflow. | Compare normal Qt metadata and the boundary inputs in the client. |
| Hang fix | #26 `0f66a56`. `Telegram/SourceFiles/export/output/export_output_html.cpp`, `MakeLinks`, advances only when the match starts after the current offset. A URL starting at offset zero can stall the loop. The Rust `linkify` in `Telegram/rust/desktop_algorithms/src/export_html.rs` emits the anchor and advances. | Record the intended fix and compare byte output for terminating cases. Include a leading URL in the eventual comparison fixtures. |
| Crash avoidance | #27 `8f036d6`. `Telegram/SourceFiles/data/data_search_controller.cpp` leaves the messages pointer null for `messagesNotModified` in global search. The pinned path could dereference it. The merged path returns an empty result on the null page. See also `Telegram/rust/desktop_algorithms/src/search_controller.rs` for adjacent pagination logic. | Establish whether the server can send this variant with the request hash used here. Compare empty-page continuation and completion callbacks. |
| C++ undefined behavior | In `InviteLinks::joinedFirstSliceValue`, a negative `fullCount` on the trimming path could move the native erase iterator before the list. The Rust preview planner keeps zero rows in that case. | Check the provisional snapshot and subsequent fetch with valid counts and record whether negative counts are reachable. |
| C++ undefined behavior | Wallpaper preview scaling multiplies the image dimension by the box width. The pinned C++ uses signed int arithmetic. Rust uses a 64-bit intermediate, divides, then narrows the result for Qt. | The gallery thumbnail crop also uses 64-bit aspect-ratio products before integer division. Compare ordinary and extreme aspect ratios when running the preview fixtures. |
| C++ undefined behavior | #7 `57413d9`. `Telegram/SourceFiles/iv/editor/iv_editor_page_table_grid.cpp` sums normalized column spans in signed `int`. An overflowing sum is undefined. `Telegram/rust/iv_table_grid/src/lib.rs` saturates this accumulation at `i32::MAX`. #22 also saturates the known reply count's increment where the original signed `*known + 1` would overflow. | Record the chosen bounds separately from the defined reply-total conversion above. Check caller limits and in-range behavior when validation starts. |

For phase-1 progress, record production entry points, Rust call paths, and remaining C++ logic or adapters. An FFI call replacing one algorithm earns function-level coverage. Whole-file source credit requires mapping every responsibility in the original file, including lifecycle and error paths. Build and runtime parity require separate evidence. This ledger is a set of known findings from source review and does not establish exhaustive parity.

## Remaining estimation work

1. Map pinned CMake source and target membership for Windows, macOS and Linux, including optional helper processes, updater variants, test harnesses and diagnostic switches.
2. Inspect pinned module manifests and licenses, including nested dependencies, to identify the client-linked authored portions of shared libraries and the Telegram modules. Track already-Rust paths and platform bindings as separate integration work.
3. Inventory build generators, schemas, state formats and templates by behavior. Prioritize persistence, MTProto ordering, rendering and native event lifecycles for call-path review and later comparison.
4. Review all merged ports at their production callers for observable differences, including FFI failures, invalid inputs, narrowing, ordering and timing. For each supported difference, restore parity or record an explicit decision before the source phase is marked ready.
