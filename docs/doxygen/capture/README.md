# Regenerating Coin documentation figures

When an example changes, its picture should tell the same story as its source.
This guide shows documentation maintainers how to regenerate the PNGs in the
[classic example gallery](../../../examples/qt6-capture/README.md) and the API
reference. The Qt 6 and Quarter viewer captures the whole window when the
viewer itself is part of the example. It saves just the rendered scene for
reference figures. Both workflows write to scratch directories for review
before updating the checked-in images.

## Build the capture viewer

Use Linux with a C++17 compiler, CMake, OpenGL development libraries, Qt 6 Widgets and OpenGL Widgets, Xvfb with `xauth`, and DejaVu Sans. The reference images were captured with Qt 6.4.2, Quarter 1.2.3 and Coin 4.0.10. The Coin revision was [`f73b679140b`](https://github.com/coin3d/coin/commit/f73b679140b9d72a8c726d45c97f295d532fbf98). Keep the Qt, font and Mesa versions fixed when comparing pixels between captures.

From the Coin repository root, create a scratch directory. Run the remaining steps in the same shell.

```sh
work_dir="$(mktemp -d)"
```

If Coin and Quarter are already installed with Qt 6, set `prefix` to their install prefix and skip to [Build the viewer](#build-the-viewer). For separate installations, set `prefix` to the two install prefixes in a quoted, semicolon-separated list.

### Build and install the dependencies

```sh
prefix="$work_dir/install"

cmake -S . -B "$work_dir/coin-build" \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$prefix" \
  -DCOIN_BUILD_TESTS=OFF
cmake --build "$work_dir/coin-build" --target install --parallel

git clone https://github.com/coin3d/quarter.git "$work_dir/quarter"
git -C "$work_dir/quarter" checkout e57b54a05401afc900c907fa06c3eb07c469ef94
git -C "$work_dir/quarter" submodule update --init --recursive
cmake -S "$work_dir/quarter" -B "$work_dir/quarter-build" \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$prefix" \
  -DCMAKE_PREFIX_PATH="$prefix" -DQUARTER_USE_QT6=ON
cmake --build "$work_dir/quarter-build" --target install --parallel
```

### Build the viewer

```sh
git clone https://github.com/coin3d/ivexamples.git "$work_dir/ivexamples"
git -C "$work_dir/ivexamples" checkout 34ecfe34757ae0d5bd5759ba6735e9f041e164be
cmake -S docs/doxygen/capture -B "$work_dir/capture-build" \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$prefix" \
  -DIVEXAMPLES_DIR="$work_dir/ivexamples"
cmake --build "$work_dir/capture-build" --parallel
capture="$work_dir/capture-build/coin-example-capture"
```

## Regenerate the classic example gallery

Run this in the same shell as the build. Xvfb provides a fixed screen and Mesa renders in software. The viewer saves each window as a PNG after a rendered frame.

```sh
sources="$work_dir/ivexamples"
output="$work_dir/captures"
mkdir -p "$output"

LIBGL_ALWAYS_SOFTWARE=1 QT_SCALE_FACTOR=1 QT_QPA_PLATFORM=xcb \
  xvfb-run -a -s "-screen 0 1280x800x24 -noreset" sh -eu -c '
    capture=$1
    sources=$2
    output=$3
    for example in hello-cone transform-ordering indexed-face-set pick-action toolmaker-nodes; do
      "$capture" "$example" "$sources" --output "$output/$example.png"
    done
    "$capture" pick-action "$sources" --pick 390,276 --output "$output/pick-action-selected.png"
  ' capture "$capture" "$sources" "$output"
```

The pick coordinates are relative to the top-left of the viewport, below the header. For an interactive check on a desktop session, run `"$capture" pick-action "$sources"` and click either star-shaped object in the viewport.

Compare the generated PNGs with the checked-in gallery. Copy the reviewed replacements to [the gallery image directory](../../../examples/qt6-capture/images/).

## Regenerate the API reference images

Use Python 3.9 or later. Run the command from the Coin repository root after building the viewer above. The script regenerates 33 of the 35 reference figures covered here. It reads Inventor scene blocks and the documented mesh coordinates from the Coin source, loads the default dragger nodes, and runs the projector example that prints an Inventor scene. The viewer saves only the rendered scene. The Text3 capture uses perspective to make the extrusion visible, and the NURBS surface and profile use cameras aligned with the historical views.

The directional light, volume texture and transparency screenshots use scenes defined in [the capture script](capture-api.py). The text captures on Linux were generated with Fontconfig resolving Arial to Liberation Sans.

The original [Centerball interaction](../images/centerballdragger_actionexample.png) and [Jack clip-plane](../images/jack-in-action.png) images document the selected handle and a cut contour on the aircraft model, respectively. Keep those two files with the regenerated figures.

```sh
LIBGL_ALWAYS_SOFTWARE=1 QT_SCALE_FACTOR=1 QT_QPA_PLATFORM=xcb \
  xvfb-run -a -s "-screen 0 1280x800x24 -noreset" \
  python3 docs/doxygen/capture/capture-api.py "$capture" "$work_dir/api-images"
```

Review the PNGs and copy the reviewed replacements to [the Doxygen image directory](../images/). The class pages refer to the images by filename. Check the images in both [Doxygen builds](../../legacy/doxygen.md), including pages that share the same dragger image.
