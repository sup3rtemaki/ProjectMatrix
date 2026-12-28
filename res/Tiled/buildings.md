# Building tiles

Place building tiles as tile objects in the `Buildings` object layer. Their
collision shapes are the rectangles defined in the tile's Collision Editor,
not the sprite's full bounds. Each rectangle becomes a solid wall for cycles,
AI, projectiles, and spawn/placement checks.

- All non-empty views in the three building spritesheets have collision
  rectangles. Empty tiles are not intended for placement.
- Keep tile objects unscaled, unrotated and unflipped. Align their top-left
  positions and all collision rectangles to the 8-pixel game grid.
- Rectangles must fit inside the sprite and must not overlap one another or
  other solid objects. Several non-overlapping rectangles can approximate an
  irregular footprint.
- After editing a tileset, export it as JSON beside its `.tsx` file. Export the
  map as JSON into `../levels/` as well. The game reads the JSON exports; Tiled
  edits the `.tmx` and `.tsx` files.
- Rebuild the game after exporting: it loads the resource copy beside the
  executable, which is refreshed by the build. Restart a running game to load
  the updated map.
