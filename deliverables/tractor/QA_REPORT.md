# QA report — T-85 4x4 Utility Tractor

- GLB: `tractor_t85.glb`
- SHA-256: `316a682e9025de2811c150707d9bd2f301f86f9aee7041bf94de5164f78d2e41`
- Audit: parsed the exported GLB through the repository's glTF reader; counts are from the re-import, not the source builder.
- Position welding was performed on temporary diagnostic arrays only; the delivered asset was not modified by QA.

## Automatic geometry checks

| Check | Result | Measured value |
|---|---:|---:|
| Re-imported mesh count | PASS | 140 |
| Re-imported triangles = GLB metadata | PASS | 54844 / 54844 |
| Dimensions (X × Y × Z) | PASS | 2.5380 × 2.9501 × 4.2640 m |
| NaN/Inf position + normal components | PASS | 0 + 0 |
| Degenerate triangles (area < 1e-12 m²) | PASS | 0 |
| Non-unit vertex normals (tolerance 1e-3) | PASS | 0 |
| Raw boundary edges before positional weld | INFO | 24848 (includes hard-normal index splits) |
| Boundary edges after diagnostic weld | INFO | 24 total; 24 expected glazing; 0 unexpected |
| Welded non-manifold edges | PASS | 0 |
| Shared-edge winding consistency | PASS | 0 inconsistent edges |
| Closed-shell signed-volume orientation | PASS | 619 components; 0 inward; 0 zero-volume |
| Triangles collapsed by diagnostic weld | PASS | 0 |

### Interpreting open edges

The only remaining open surface is `Cab_Glass_Panels` (24 welded boundary edges): these are intentional thin, transparent window panes, marked double-sided in glTF. Every opaque mesh is closed under the 1e-5 m positional-weld diagnostic; the remaining open-edge count for opaque parts is zero. Raw edge counts are not interpreted as holes because hard-normal splits duplicate vertex indices at the same position.

## Repairs applied in this iteration

1. Replaced UV spheres with a single top/bottom pole and triangular fans; removed zero-area pole faces.
2. Rebuilt each agricultural tread chevron as one connected prism, removing coincident inner walls between its left and right arms.
3. Added inner skins and closed return flanges to both rear fender crowns and side skirts.
4. Replaced segmented uncapped fender-edge rods with continuous closed arch tubes.
5. Re-rendered from the exported GLB with opaque back-face culling; visual review is separate from numeric topology checks.

## Not run / limitations

- Unity/Godot/Unreal target-project import: **NOT RUN** (no target engine/project specified in the environment).
- Print watertightness and self-intersection tests: **NOT RUN**; this is a multi-object game asset, not a single printable solid.
- Visual review is recorded separately from numeric checks; no engine-wide `production-ready` claim is made.
