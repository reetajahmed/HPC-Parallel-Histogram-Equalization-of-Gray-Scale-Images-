# Algorithm

1. Read the grayscale image.
2. Histogram: `H(i)` = number of pixels with intensity `i` (256 bins).
3. `CDF(i) = H(0) + ... + H(i)`
4. `CDF_min` = first nonzero CDF value.
5. `LUT(i) = round((CDF(i) - CDF_min) / (N - CDF_min) * 255)`
6. `Output(x,y) = LUT(Input(x,y))`
7. Save the result.

`N` is the total number of pixels.

## Shared conventions

Identical output across versions depends on all three following these:

- **Rounding:** halves round up. Using integers avoids floating-point differences: with `d = N - CDF_min`, `LUT(i) = (2*255*(CDF(i) - CDF_min) + d) / (2*d)`.
- **Bins below the first used intensity** (`CDF(i) < CDF_min`): `LUT(i) = 0`. Check before subtracting, since counts are unsigned.
- **Constant image** (`N == CDF_min`): identity LUT, so the image is unchanged.
- **Output format:** lossless, never JPEG.
