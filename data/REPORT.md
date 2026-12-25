# Primitive positive (4,1,4) merges, 1..20,000,000

Inclusive stages in plan order. Cells are planned, not a CPU audit count.

| Stage / total | Bands | Cells | Tuples | Distinct e | CSV SHA-256 |
|---|---:|---:|---:|---:|---|
| 1..2,000,000 | 5 | 400 | 9,016 | 8,960 | `6ddf598dcf0b99cb8bc8fd72b28d145e09c3b267640d4d35385ff04904300823` |
| 2,000,001..4,000,000 | 18 | 1,440 | 9,171 | 9,109 | `b23c4d2ec22d9f562e1c61ac741d6361b6b974d031167d6cf5dea04fbc491a5e` |
| 4,000,001..6,000,000 | 41 | 3,280 | 9,250 | 9,182 | `da2e6a3b714b4c291160b136a8210dbd3ca0049518d93c5b346ec12ea95cab43` |
| 6,000,001..8,000,000 | 72 | 5,760 | 9,236 | 9,182 | `0ca84ca38becbd8d6e8bcb7be7d6099f90fad4f522232d78e6b590eb39ddf8ef` |
| 8,000,001..10,000,000 | 112 | 8,960 | 9,193 | 9,131 | `f48b1aae76d27daf61d5da474553f51809a6a365d8ef3a8db4afd688e8377edf` |
| **1..10,000,000** | 248 | 19,840 | 45,866 | 45,564 | `85f898c16a60b2cc465647cd714692fc600c4e7941e5da16d432bb366be20f9b` |
| 10,000,001..12,000,000 | 160 | 12,800 | 9,078 | 9,020 | `8cdb56b0828cd7cd737a9a58c90568d75004ebfc1911efd741073fbd30d9a646` |
| 12,000,001..14,000,000 | 218 | 17,440 | 9,206 | 9,136 | `4569b36c2ffb9cdccf8be3999d19b5217fca7d46bd48b8e48e8adc0cc90af22d` |
| 14,000,001..16,000,000 | 285 | 22,800 | 9,288 | 9,229 | `6eb46e6140cd35af971f1300f68f1a082acc953cb2ccd4e4533d53abc9b44a67` |
| 16,000,001..18,000,000 | 360 | 28,800 | 9,337 | 9,285 | `868c8adebd22b7bba0398cf2adb754ea5fb0b5c22526872a627786ffe04f9386` |
| 18,000,001..20,000,000 | 445 | 35,600 | 9,251 | 9,189 | `b6af2eb2a66b3223dda284a3e6e16425e3dbf2d7dfed8dc6b73fd8ef00aaabb5` |
| **10,000,001..20,000,000** | 1,468 | 117,440 | 46,160 | 45,859 | `69b4c1bd8d24c956cd7fe6ba5dd205541ea811035985d44cd2dc18359817418c` |
| **Full** | 1,716 | 137,280 | 92,026 | 91,423 | `959358ad6e67da0e0762c049cb9a0855eb84542ba43e04f1f25e918a91360cbd` |

| Tuples per e | Distinct e |
|---:|---:|
| 1 | 90,822 |
| 2 | 599 |
| 3 | 2 |

Full CSV: 3,709,663 bytes.

## Reference comparison

The search through 10,000,000 reproduced [Eugene Go's reference CSV](https://drive.google.com/file/d/1lEEdTOVH_7V-dHQl1PjqPx5Emw8K4qm5/view)
byte for byte. The first 45,867 lines of the catalog are the header and
45,866 independently generated rows. From the repository root:

~~~sh
head -n 45867 data/primitive-20m.csv | shasum -a 256
~~~

The expected SHA-256 for both this prefix and the reference file is
`85f898c16a60b2cc465647cd714692fc600c4e7941e5da16d432bb366be20f9b`.
This comparison does not cover the extension above 10,000,000.
