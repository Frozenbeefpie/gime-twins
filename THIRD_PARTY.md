# Third-party material

The functions `gime_row_pending`, `gime_row_toggle` and `gime_row_next` in `src/gime.c` contain a C translation of equations from `gime_vrow.v`, `gime_vsel.v` and `gime87_vrow.v` in the [gime-die](https://github.com/brazilofmux/gime-die) project. `src/gime_video.c` is a C model written from the picture modules of the same project (`gime86_top.v`, `gime87_top.v` and the modules they use, commit 5f724bd), including the end of frame rule from `gime_vcount.v`. They are used under this license:

MIT License

Copyright (c) 2026 Stephen Dennis

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
