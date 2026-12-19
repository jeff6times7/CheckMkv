# CheckMkv

CheckMkv opens each file read-only and reports whether TagLib accepts it
as a Matroska file. By default it uses TagLib 2.3.2 to match Gerbera on tower04.

## Build and install

From the project directory on macOS or Linux, run

```sh
make
```

The first default build downloads TagLib from taglib.org, verifies its SHA-256
checksum and builds it as a static library. The archive, source, build
files, headers and library stay in `local/`. Subsequent builds reuse them
offline. Make creates `~/bin` if needed and installs `~/bin/checkmkv`,
replacing any previous copy.

The build requires Make, a C++17 compiler, CMake, Ninja, curl, tar, patch, shasum
and zlib development headers. No system TagLib installation is needed.

| Command | Result |
| --- | --- |
| `make` or `make install` | Build and install in `~/bin`. |
| `make build` | Build `./checkmkv` without installing it. |
| `make VERSION=master build` | Build `./checkmkv` against the latest TagLib master. |
| `make VERSION=master` | Build and install that version in `~/bin`. |
| `make clean` | Remove `./checkmkv` and `local/`. Keep the installed command. |

With `VERSION=master`, Make uses Git to clone or update
[TagLib](https://github.com/taglib/taglib.git) and its submodules in
`local/taglib-git`. Each invocation checks GitHub for updates. The two
builds are cached separately, so `make build` switches back to 2.3.2
without a clean. Upstream parser changes may require updating the patches.

To build on another machine, copy `Makefile`, `checkmkv.cpp`,
`measurements.h` and all three `taglib-*.patch` files into a
fresh directory and run `make` there. CMake caches absolute paths, so
leave the generated `local/` directory behind.

## Check files and directories

```sh
~/bin/checkmkv "/path/to/first movie.mkv" "/path/to/second movie.mkv"
~/bin/checkmkv "/path/to/movies"
~/bin/checkmkv --recursive --details "/path/to/movies" "another movie.mkv"
```

By default, CheckMkv checks only files directly inside each directory.
Use `--recursive` to include subdirectories. Scans match `.mkv` regardless
of case and skip symbolic links. You can mix directories and individual
files. Explicit files are checked regardless of extension.

By default, CheckMkv skips files and directories whose names start with
a dot, including those in explicit paths. Use `--hidden` to include them.
For example, `checkmkv --recursive --hidden .` includes hidden files and
descends into hidden subdirectories.

Each run checks a file only once, even if it appears through hard links,
explicit symbolic links, repeated arguments or overlapping directory scans.
The output shows the first path checked.

The exit status is 1 if any file is invalid or a scan fails, and 0 otherwise.
An `INVALID` result from TagLib alone does not prove the video is damaged
or unplayable.

## Show Matroska details

```sh
~/bin/checkmkv --details "first movie.mkv" "second movie.mkv"
```

Use `-d` or `--details` before the files. Each valid file's status line
is followed by the document type and version, segment title, duration,
bitrate, audio properties, and any tags, chapters and attachments.
TagLib may return empty strings or zeros for unavailable properties.

`Property` lines show TagLib's normalized metadata. `Tag` lines show
Matroska simple tags with their numeric target type, applicable UIDs,
language and default flag. The same value can appear in both views.
Binary tags and attachments show byte counts instead of their contents.

For both valid and invalid files, `--details` reports the peak element
count per recursive read, peak children per parent, deepest nesting,
longest element ID and size VINT, chained SeekHead requests and observed
float sizes alongside TagLib's limits. An `n/a` means the parser did not
observe that field. A zero first byte indicates a width of at least 9 bytes.

The build applies a local patch to collect these measurements without
changing TagLib's checks. They describe the metadata TagLib examined,
not every element in the file. Counts include the candidate that triggered
a limit. For example, 50001 against a limit of 50,000 means TagLib found
one more element than allowed and stopped that read.

On current TagLib master, sections share an element budget based on file
size. `--details` shows the cumulative peak and the budget TagLib calculated.
The per-parent limit still applies separately.

When a section exceeds the element limit, `--details` names the section
and separately counts its elements, including nested elements. For Cues,
it also reports the number of cue points. This pass reads element headers
and skips payloads. If it cannot finish, the total is shown as unavailable.
The extra count does not change TagLib's verdict or the exit status.

For invalid files, details distinguish an open failure from a parser
failure and include TagLib's diagnostics. A fast retry has its own
measurements and shows its segment scan window in bytes.

For files larger than 512 KiB
that opened but failed parsing, CheckMkv also tries TagLib's fast scan.
This can skip the cue index and recover partial metadata. The original
`INVALID` result and exit status 1 still apply.

Use `--` before the first
filename to stop option parsing, for example `checkmkv -d -- -d`.
