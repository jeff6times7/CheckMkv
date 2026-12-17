# CheckMkv

CheckMkv opens each file read-only and reports whether TagLib accepts it
as a Matroska file. It uses TagLib 2.3.2 to match Gerbera on tower04.

## Build and install

From the project directory on macOS or Linux, run

```sh
make
```

The first build downloads TagLib from taglib.org, verifies its SHA-256
checksum and builds it as a static library. The archive, source, build
files, headers and library stay in `local/`. Subsequent builds reuse them
offline. Make creates `~/bin` if needed and installs `~/bin/checkmkv`,
replacing any previous copy.

The build requires Make, a C++17 compiler, CMake, Ninja, curl, tar, shasum
and zlib development headers. No system TagLib installation is needed.

| Command | Result |
| --- | --- |
| `make` or `make install` | Build and install in `~/bin`. |
| `make build` | Build `./checkmkv` without installing it. |
| `make clean` | Remove `./checkmkv` and `local/`. Keep the installed command. |

To build on another machine, copy `Makefile` and `checkmkv.cpp` into a
fresh directory and run `make` there. CMake caches absolute paths, so
leave the generated `local/` directory behind.

## Check files

```sh
~/bin/checkmkv "/path/to/first movie.mkv" "/path/to/second movie.mkv"
```

The exit status is 1 if any file is invalid and 0 otherwise.
An `INVALID` result from TagLib alone does not prove the video is damaged
or unplayable.
