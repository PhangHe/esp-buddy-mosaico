# Chinese frequency list

`chinese_freq_top3000.txt` is a one-line list of the 3,000 most frequent
simplified Han characters, derived by summing the frequencies of every word that
contains each character in the `dict.txt` word-frequency dictionary shipped with
[jieba](https://github.com/fxsjy/jieba) 0.42.1 (MIT). It is build-time data for
`tools/build_font_charset.py` only and is not needed at runtime.

The font generator always adds ASCII, curated punctuation, every Han character
from the Host demo, UI generator, controller/header strings, and then the first
`TOP_N` entries of this list (currently 1,800); the resulting corpus is 1,938
characters (1,803 Han). Edit both the generator constant and this note if the
coverage changes, then regenerate the regular/bold fonts and the scene, and
rerun the scenario suite and bundle budget check.
