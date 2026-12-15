# Map archive

A map can ship its own models, textures and sounds in one archive named `map.big` in the folder of the map, next to
the `.map` file. Generals Online mounts the archive while the map is loaded and unmounts it when the next map loads.
The `map.ini` of the map defines the objects and audio events that use the files.

## What the archive may hold

`map.big` is a plain BIG archive. Only these paths inside it are mounted, with no subfolders:

| Path | Extensions |
| --- | --- |
| `Art\W3D\` | `.w3d` |
| `Art\Textures\` | `.tga`, `.dds` |
| `Data\Audio\Sounds\` | `.wav`, `.mp3` |

Every other entry is ignored, as is an archive with more than 4096 entries.

## Additions only

A file of the archive is mounted only when the game has no file of that name yet. A name counts as taken when a loose
file or any other archive holds it with any extension of the same row, so a `.dds` cannot stand in for a retail `.tga`.
The archive also sits below every other archive in the lookup order. A map can therefore add assets and never replace
one of the game, of a data pack or of a mod. The log names how many files were left out.

Give the files a prefix of the map, as two maps may otherwise pick the same name.

## Transfer

The lobby sends `map.big` with the other files of the map to players that do not have the map. The archive may be up
to 8 MB.

## Maps of a data pack

A map inside a data pack keeps its `map.big` in its map folder inside the pack. The archive is read in place, from the
pack file or the pack folder.

## Limits

- A sound of one map archive stays in the audio cache, so a later map with a sound of the same name may play the older
  one until the cache drops it.
- A model that the game logic reads, such as one with weapon bones, must be the same for every player. A player that
  has the map without its archive does not receive the archive.
