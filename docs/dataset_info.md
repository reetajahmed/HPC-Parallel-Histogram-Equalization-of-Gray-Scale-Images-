# Dataset

Location: `Grayscale images/`. The per-image list is in [dataset_inventory.csv](dataset_inventory.csv) (file, format, width, height, pixels, stored mode, file size).

| | |
|---|---|
| Images | 61 |
| Format | JPEG, 8 bits per sample |
| Stored as | 3 channels (RGB) with gray content; `loadImage()` reads one 8-bit channel |
| Smallest | `cat.jpeg`, 275 x 183 (50,325 pixels) |
| Largest | `pexels-esten-erbol-3870791-10850090.jpg`, 6000 x 8000 (48,000,000 pixels) |
| Median size | about 17.9 million pixels |
| All images | 1,085,123,730 pixels, 89 MB of files |

Pixels per image:

| Pixels | Images |
|---|---|
| below 1 million | 1 |
| 1 to 5 million | 1 |
| 5 to 10 million | 11 |
| 10 to 20 million | 22 |
| 20 million and more | 26 |

The small `cat.jpeg` shows the overhead of parallelism on an image that is too small to benefit; the rest are camera-size photos.
