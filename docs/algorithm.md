# Algorithm

Follows the steps in the [project description](HPC%20Projects%20Fall%202026.pdf) (Project #4).

1. Read the grayscale image.
2. Histogram: `H(i)` = number of pixels with intensity `i` (256 bins).
3. Probability: `P(i) = H(i) / N`
4. Cumulative probability: `P(0) + ... + P(i)`, which equals `CDF(i) / N` where `CDF(i) = H(0) + ... + H(i)`
5. `LUT(i) = floor(CDF(i) / N * 255)`
6. `Output(x,y) = LUT(Input(x,y))`
7. Save the result.

`N` is the total number of pixels.

## Shared conventions

Identical output across versions depends on all three following these:

- **Integers:** `LUT(i) = (CDF(i) * 255) / N` with 64-bit unsigned counts. Integer division floors exactly, while summing floating-point probabilities can floor to the wrong value.
- **Constant image:** no special case; every pixel becomes 255.
- **Output format:** lossless (PNG or BMP), never JPEG.

## Worked example

The project description scales a 16-pixel image to 20 instead of 255. Expected mapping:

| Intensity | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
|---|---|---|---|---|---|---|---|---|
| Count | 1 | 3 | 3 | 2 | 2 | 1 | 3 | 1 |
| LUT | 1 | 5 | 8 | 11 | 13 | 15 | 18 | 20 |
