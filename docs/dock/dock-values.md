| Group | Value | Reference | Ours | Result |
|---|---|---|---|---|
| Dock | height (u) | 92 | 92 | ok |
| Dock | width (u) | 480 | 480 | ok |
| Sky | hairline on top, 1 u (row 0) | #1E1E21 | #1E1E21 | ok |
| Sky | hairline is 1 u (row 1 is not the hairline) | row 1 != #1E1E21 | #06070A | ok |
| Sky | ground, median of the area | #06070A | #06070A | ok |
| Sky | no nebula, no gold (brightest ground pixel is a star, never gold) | no R-B > 40 at ground level | 90th percentile of R-B: -4 | ok |
| Sky | stars (about 32 per 480 x 104 u) | 28.3 for 480 x 92 | 28 | ok |
| Sky | sizes 0.7-1.3 / 1.4-2.2 / 2.4-3.2 u (75 / 18 / 7 %) | 75 / 18 / 7 % | 21 / 6 / 1 of 28 (75 / 21 / 4 %) | ok |
| Sky | only the largest class has a glow (2 x size, spread 0.4 x size, alpha .35) | glow only for 2.4-3.2 u | 1 glows, all of size >= 2.4 | ok |
| Sky | colours white / #D6E2FF / #BED2FF / #FFECC8 (50 / 30 / 10 / 10 %) | 50 / 30 / 10 / 10 % | 15 / 5 / 3 / 5 of 28 | ok |
| Sky | alpha 0.45 to 0.98 | 0.45 .. 0.98 | 0.47 .. 0.98 | ok |
| Sky | stars drawn sharp at the real resolution (bright blobs in the quiet area, from the list: 10 with d >= 1) | about 10 | 14 | ok |
| GO | diameter (u) | 66 | 66 | ok |
| GO | top (u) | 13 | 13 | ok |
| GO | bottom edge (u) | 79 | 79 | ok |
| GO | centre x (u) | 240 | 240 | ok |
| GO | centre y (u), the centre line | 46 | 46 | ok |
| GO | rim width (u), coverage of the top rim | 2.5 | 2.51 | ok |
| GO | rim colour (row 14, x 240) | #D4AF37 | #D4AF37 | ok |
| GO | ground just inside the top rim (the radial gradient, #2A2416 at the top to #0F0F11 at 70 %) | #292316 | #292316 | ok |
| GO | ground at y 30 (the radial gradient, #2A2416 at the top to #0F0F11 at 70 %) | #231E15 | #231E15 | ok |
| GO | ground left, centre line (the radial gradient, #2A2416 at the top to #0F0F11 at 70 %) | #181613 | #181613 | ok |
| GO | ground just inside the bottom rim (the radial gradient, #2A2416 at the top to #0F0F11 at 70 %) | #101011 | #101011 | ok |
| GO | glow 2 u above the rim: alpha (0 0 8 gold .22) | 0.068 | 0.073 | ok |
| GO | glow 4 u above the rim: alpha (0 0 8 gold .22) | 0.035 | 0.039 | ok |
| GO | glow 8 u above the rim: alpha (0 0 8 gold .22) | 0.005 | 0.005 | ok |
| GO | glow 12 u above the rim: alpha (0 0 8 gold .22) | 0.000 | 0.000 | ok |
| GO | word colour (brightest pixel of the word) | #FFF3C4 | #FFF3C4 | ok |
| GO | word centre x (u), GO's centre | 240 | 240 | ok |
| GO | word centre y (u), the centre line (cap height of 20 u Space Grotesk 700) | 46 | 46 | ok |
| GO | word height (u), ink of G and O at 20 u Space Grotesk Bold | 14.4 | 14 | ok |
| GO | word width (u), ink of G + 3 u letter spacing + ink of O | 27.9 | 26 | ok |
| GO pressed | diameter (u), scale 0.92 of 66 | 60.72 | 60 | ok |
| GO pressed | centre y (u), stays on the centre line | 46 | 46 | ok |
| Chevrons | left chevron 1: centre y (u), the centre line | 46 | 46 | ok |
| Chevrons | left chevron 1: centre x (u), box centre 168 | 168 | 168 | ok |
| Chevrons | left chevron 1: opacity (.2 .45 .8, brightest next to GO) | 0.20 | 0.20 | ok |
| Chevrons | left chevron 2: centre y (u), the centre line | 46 | 46 | ok |
| Chevrons | left chevron 2: centre x (u), box centre 180 | 180 | 179.5 | ok |
| Chevrons | left chevron 2: opacity (.2 .45 .8, brightest next to GO) | 0.45 | 0.44 | ok |
| Chevrons | left chevron 3: centre y (u), the centre line | 46 | 46 | ok |
| Chevrons | left chevron 3: centre x (u), box centre 192 | 192 | 192 | ok |
| Chevrons | left chevron 3: opacity (.2 .45 .8, brightest next to GO) | 0.80 | 0.79 | ok |
| Chevrons | right chevron 1: centre y (u), the centre line | 46 | 46 | ok |
| Chevrons | right chevron 1: centre x (u), box centre 288 | 288 | 288 | ok |
| Chevrons | right chevron 1: opacity (.2 .45 .8, brightest next to GO) | 0.80 | 0.79 | ok |
| Chevrons | right chevron 2: centre y (u), the centre line | 46 | 46 | ok |
| Chevrons | right chevron 2: centre x (u), box centre 300 | 300 | 300.5 | ok |
| Chevrons | right chevron 2: opacity (.2 .45 .8, brightest next to GO) | 0.45 | 0.44 | ok |
| Chevrons | right chevron 3: centre y (u), the centre line | 46 | 46 | ok |
| Chevrons | right chevron 3: centre x (u), box centre 312 | 312 | 312 | ok |
| Chevrons | right chevron 3: opacity (.2 .45 .8, brightest next to GO) | 0.20 | 0.20 | ok |
| Chevrons | glyph height (u), 18 u box with stroke 2.2 | 17.5 | 16.67 | ok |
| Chevrons | pitch (u) | 12 | 12 | ok |
| Chevrons | gap between GO's edge and the left chevron's box (u) | 10 | 10 | ok |
| Chevrons | gap between GO's edge and the right chevron's box (u) | 10 | 10 | ok |
| Handle left | visible width (u), of a 68 u box | 42 | 42 | ok |
| Handle left | top (u) | 24 | 24 | ok |
| Handle left | height (u) | 44 | 44 | ok |
| Handle left | centre y (u), the centre line | 46 | 46 | ok |
| Handle left | border width (u) | 2 | 2.01 | ok |
| Handle left | border colour | #D4AF37 | #D4AF37 | ok |
| Handle left | radius 22 u: the outer edge follows the semicircle (largest deviation over 7 rows) | <= 1.0 u | 0.55 u | ok |
| Handle left | fill at y 28 (gradient #2A2416 to #14120C, t 0.10) | #282215 | #282215 | ok |
| Handle left | fill at y 31 (gradient #2A2416 to #14120C, t 0.17) | #262114 | #262114 | ok |
| Handle left | fill at y 61 (gradient #2A2416 to #14120C, t 0.85) | #17150D | #17150D | ok |
| Handle left | fill at y 64 (gradient #2A2416 to #14120C, t 0.92) | #16130D | #16130D | ok |
| Handle left | glow 2 u beyond the end: alpha (0 0 14 gold .28, sigma 7) | <= 0.139 and > 0.01 | 0.083 | ok |
| Handle left | glow 6 u beyond the end: alpha (0 0 14 gold .28, sigma 7) | <= 0.085 and > 0.01 | 0.039 | ok |
| Handle left | glow 10 u beyond the end: alpha (0 0 14 gold .28, sigma 7) | <= 0.051 and > 0.01 | 0.015 | ok |
| Icon bell | centre x (u): 25 u from the box's inner edge | 17 | 17 | ok |
| Icon bell | centre y (u), the centre line | 46 | 46 | ok |
| Icon bell | distance of the centre from the inner edge (u) | 25 | 25 | ok |
| Icon bell | glyph fits its 24 u box | <= 24 x 24 | 16 x 20 | ok |
| Icon bell | icon colour (brightest pixel) | #FFF3C4 | #FFF3C4 | ok |
| Handle right | visible width (u), of a 68 u box | 42 | 42 | ok |
| Handle right | top (u) | 24 | 24 | ok |
| Handle right | height (u) | 44 | 44 | ok |
| Handle right | centre y (u), the centre line | 46 | 46 | ok |
| Handle right | border width (u) | 2 | 2.01 | ok |
| Handle right | border colour | #D4AF37 | #D4AF37 | ok |
| Handle right | radius 22 u: the outer edge follows the semicircle (largest deviation over 7 rows) | <= 1.0 u | 0.55 u | ok |
| Handle right | fill at y 28 (gradient #2A2416 to #14120C, t 0.10) | #282215 | #282215 | ok |
| Handle right | fill at y 31 (gradient #2A2416 to #14120C, t 0.17) | #262114 | #262114 | ok |
| Handle right | fill at y 61 (gradient #2A2416 to #14120C, t 0.85) | #17150D | #17150D | ok |
| Handle right | fill at y 64 (gradient #2A2416 to #14120C, t 0.92) | #16130D | #16130D | ok |
| Handle right | glow 2 u beyond the end: alpha (0 0 14 gold .28, sigma 7) | <= 0.139 and > 0.01 | 0.083 | ok |
| Handle right | glow 6 u beyond the end: alpha (0 0 14 gold .28, sigma 7) | <= 0.085 and > 0.01 | 0.039 | ok |
| Handle right | glow 10 u beyond the end: alpha (0 0 14 gold .28, sigma 7) | <= 0.051 and > 0.01 | 0.015 | ok |
| Icon moon | centre x (u): 25 u from the box's inner edge | 463 | 462.5 | ok |
| Icon moon | centre y (u), the centre line | 46 | 46 | ok |
| Icon moon | distance of the centre from the inner edge (u) | 25 | 24.5 | ok |
| Icon moon | glyph fits its 24 u box | <= 24 x 24 | 17 x 18 | ok |
| Icon moon | icon colour (brightest pixel) | #FFF3C4 | #FFF3C4 | ok |
| Centre line | GO, word, 6 chevrons, 2 handles and 2 icons share y 46 (equal space above and below) | all 46 | 12 values, 46.00 .. 46.00 | ok |
