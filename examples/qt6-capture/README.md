# Classic Coin examples in Quarter

A cone turns red. Two copies of a temple take different shapes. A click
finds a star-shaped object. Each example gives you one detail to look for
and a short path from the picture back to the scene graph. All five scenes
are shown in a Qt 6 window using `QuarterWidget`.
Each image captures the 640 × 480 application area at 1× scale, including the
scene title and the viewer. The indexed mesh and the Toolmaker node classes
come from [ivexamples](https://github.com/coin3d/ivexamples). The other three
scenes use the geometry and transforms of the book examples with a Quarter
camera and headlight.

## HelloCone

Where does the red come from? In the [HelloCone capture](images/hello-cone.png),
an `SoMaterial` sets the color before Coin visits the `SoCone`. Look for those
two nodes in the scene graph to see how the cone gets its appearance.

## TransformOrdering

Both temples use the same geometry. In the [TransformOrdering capture](images/transform-ordering.png),
the one on the right looks flattened. Follow each temple's branch and compare
the order of the scale and the rotation. Changing that order changes the
direction in which the temple is stretched.

## IndexedFaceSet

Follow the edge of a colored face until it meets the next one. Each face of
this stellated dodecahedron lists indices into a shared coordinate array.
Adjacent faces can reuse the same corner and still have different colors.

![A stellated dodecahedron with colored faces in the Quarter viewer](images/indexed-face-set.png)

## PickAction

The [initial view](images/pick-action.png) shows two objects made from the
same star-shaped model. The scene draws that model in two places so you can
aim at either copy. When you click, `SoRayPickAction` casts a ray through the
clicked point in the viewport and finds the closest hit. In the
[second capture](images/pick-action-selected.png), the white ring marks the
click on the red star. The header reports an `IndexedTriangleStripSet`
and a path four nodes long.

## Toolmaker custom nodes

Which children get drawn in the [Toolmaker capture](images/toolmaker-nodes.png)?
The custom `Alternate` node visits every other child during rendering. The two
visible pyramids show what that choice looks like in a scene with custom
geometry, materials, and transparency.

To study or run the original examples, see the [classic examples and tutorials index](../README.md#classic-examples-and-tutorials).

The [documentation capture guide](../../docs/doxygen/capture/README.md) covers
the tool maintainers use to regenerate these images.
