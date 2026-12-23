# Mango Community

## Sharing a pack

Choose **Copy Pack**, review the text and paste it into **Open GitHub Draft**. Include a short description of the result. Remove personal details before posting. Submit only your own creations. A thumbs-up on the original issue counts toward the next catalog refresh.

For a transformation, try **FUN → Playground → NPC Possession → Shareable Forms**, then export **Current Transformation**. Packs use `type=form` and a model name such as `model=a_c_parrot_01`. Use 1–64 ASCII letters, digits or underscores. The game loads only models on the local list.

## Reviewing a submission

Custom challenges may specify `duration` in seconds from 15 to 600 in steps of 15, with two optional bits in `modifiers`. The first bit controls Angry Drivers and the second controls Reverse Gravity. A pack without these fields defaults to 60 seconds with no extra hazards.

Check the author and the contents of the issue. Save only the lines inside its code block as a UTF-8 `.mango` file. Review the data and test the pack in a separate story profile before adding it. The curator checks the format and limits. The game checks model keys, wardrobe compatibility and individual parts during import.

On a feature branch, run these commands from the repository root with Python 3.9 or newer. Replace the filename, issue number and creator name with the reviewed submission.

```sh
python tools/community_catalog.py --add reviewed.mango --issue 123 --author Creator
python -B tests/test_community_catalog.py
git diff -- workshop/catalog.txt
```

Adding is offline. Each issue identifies a single pack. Use `--author` to replace the default `Local` credit. The catalog accepts up to 80 entries and 256 KiB. Each author, title and type combination must be unique.

## Updating votes

```sh
python tools/community_catalog.py --refresh
python tools/community_catalog.py --refresh --issue 123
```

Use the first command for all submissions or the second for one issue. Only an explicit refresh reads GitHub. It uses one anonymous public API request per selected issue on `Lorkydey/MangoMenu`. The ranking uses the current thumbs-up count. New packs stay unranked until refreshed. If any selected request fails, the file remains unchanged. If you hit the anonymous limit, retry individual issues after the limit resets.

The tool changes only the local catalog. Review the diff and open a pull request to make it public.
