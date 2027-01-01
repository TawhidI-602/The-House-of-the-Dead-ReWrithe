# Characters (Character Creator)

[Modding Guide](../modding.md) > Characters

**What it changes.** Adds playable characters built from the game's own bodies and part models (no new art): choices
only (creature types, sizes, colors), in `.ini` files. The cut-scenes, Character Select and the Typing of the Dead 0
scenes draw the seat's character; gameplay stays first person and the game logic is the base character's. The maker itself
(Extras > Character Creator) and its keys: [../charmaker.md](../charmaker.md).

## Where the files go

```
mods\characters\<mod>\
    mod.ini                  type = character (the category already says it)
    night-shift.ini          one character: a [character] section of choices (../charmaker.md)
```

A character mod (`type = character` in its `mod.ini`) holds one or more Character Creator characters: `.ini` files beside
`mod.ini`, each a `[character]` section of choices only (creature types, sizes, colors; ../charmaker.md has the keys).
Turned on in Options > Mods, its characters show in Extras > Character Creator (read-only: "Copy to My Characters" makes a
copy of your own) and in Character Select. Try `mods\characters\example-character`. The game reads only the known keys and
checks every value (a body or part it does not offer, a size out of range, a bad color: replaced), and never loads
another file from them.

**Sharing:** only use character files and codes from people you trust. Codes (Copy Code / Paste Code in the maker) are
the safest way to share; they only hold choices, never files.

## Share codes and your own characters

The maker's **Copy Code** gives `HOTD-C1-` plus 64 characters (choices plus a checksum); **Paste Code** adds one. Your own
characters are `characters\<file>.ini` in the settings folder. Codes are the safest way to share (choices only, never
files). In online co-op each PC sends its seats' presets (a fixed 47-byte message) and the other PCs validate them (the
same checks as files and codes) and draw them.

## Tutorial: share a character as a mod

Goal: a Character Creator character that anyone can drop in and play.

1. **Make a character** in the game: Extras > **Character Creator** > New Character; pick the body, head, top, bottom, sizes
   and colors (the keys and the unlock rules: [docs/charmaker.md](../charmaker.md)). Every change is saved at once as
   `characters\<file>.ini` in the settings folder.
2. **Copy the file** into a mod folder: `mods\characters\my-characters\my-researcher.ini`. (A hand-written one starts from the
   example: `mods\characters\example-character\night-shift.ini`. The first lines are
   `[character]`, `name = My Researcher`, `body = 23`, `head = 34`, `top = 25`, `bottom = 27`, `height = 100` ...)
3. **Start the game**: the new mod is On. **Extras > Character Creator** lists My Researcher (read-only: "Copy to My Characters"
   makes your own copy to edit) and **Character Select** offers it as a card.
4. **Read `mods.log`**: under `[my-characters]  ON`: `changes:  a character: my-researcher.ini`.
5. **Easier to share: a code.** In the maker, **Copy Code** gives `HOTD-C1-...`; the other player pastes it with **Paste Code**.
   A code holds choices only.

## Limits

- Eye color is kept but not drawn; hats and hair come with a head; a creature-group character unlocks after a Chapter 4 clear.
- Choices only: no new meshes (use a [model pack](models.md) or a [rig](../rigged_characters.md) for that).

## Troubleshooting

| Symptom | Meaning |
|---|---|
| The character is not listed | The mod is Off, or the `.ini` is over 16 KB / has a line over 256 bytes; the game checks every value and replaces a bad one with a safe one. |
| A part is "wrong" | The head, top and bottom must come from bodies of the same group (Male / Female / Creature). |
