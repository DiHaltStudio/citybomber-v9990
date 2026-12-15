# Presentation and original-data inputs

- `cover.jpeg`: promotional cover adapted for the cartridge's B3 opening.
  Original City Bomber artwork belongs to its respective rights holders.
- `studio/logo.png`, `studio/dihalt34.vgm`: DiHalt Studio opening artwork and
  OPL4 score/sample data, shared with the studio's Xybots presentation.
- `original-roms.json`: SHA-256 identifiers of the ten user-supplied World
  set chips. It contains no chip data.

Native arcade resources are not stored here. `make assets` reconstructs them
under ignored directories. The world-map converter also exports TMX maps and
lossless atlases to `original/referencia/mundo/` for inspection in Tiled.
The current build reconstructs those maps from original data; editing an
exported TMX does not automatically import it back into the cartridge.

Manual illustration sources and their generated page images are tracked in
`docs/manual/source/` and `docs/manual/img/`.
