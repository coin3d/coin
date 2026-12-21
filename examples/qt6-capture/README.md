# Classic Coin examples in Quarter

These PNGs show five classic scenes in a Qt 6 window using QuarterWidget. Each image captures the 640 × 480 application area at 1× scale, including the scene title and the viewer. The indexed mesh and the Toolmaker node classes are built from [ivexamples](https://github.com/coin3d/ivexamples). The other three scenes use the same geometry and transforms as the book examples with a Quarter camera and headlight. PickAction reports the picked node and path length in the window.

| Example | What to look for |
| --- | --- |
| [HelloCone](images/hello-cone.png) | A red cone built from a material node and a shape node. |
| [TransformOrdering](images/transform-ordering.png) | The same temple geometry appears upright on the left and flattened on the right because the transforms are applied in a different order. |
| [IndexedFaceSet](images/indexed-face-set.png) | A stellated dodecahedron with colors assigned per face. |
| [PickAction initial view](images/pick-action.png) and [after picking](images/pick-action-selected.png) | A ray at the marked position hits the red star. The header shows the node type and the length of the path through the scene graph. |
| [Toolmaker custom nodes](images/toolmaker-nodes.png) | The `Alternate` node skips every other child. The two visible pyramids use custom geometry, materials and transparency. |

![A stellated dodecahedron with colored faces in the Quarter viewer](images/indexed-face-set.png)

To study or run the original examples, see the [classic examples and tutorials index](../README.md#classic-examples-and-tutorials).

The [documentation capture guide](../../docs/doxygen/capture/README.md) covers
the tool maintainers use to regenerate these images.
