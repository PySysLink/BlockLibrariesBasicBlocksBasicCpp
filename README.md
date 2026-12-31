# BlockLibrariesBasicBlocksBasicCpp

Basic blocks of PySysLink: sources, sinks, mathematics, logic, continuous and discrete systems, and more.

It is part of [PySysLink](https://github.com/PySysLink), an open source framework for the simulation of dynamic systems, and it is installed with [PySysLinkBaseBundle](https://github.com/PySysLink/PySysLinkBaseBundle). To use it, see the [installation](https://pysyslink.readthedocs.io/en/latest/installation.html) and the [block library](https://pysyslink.readthedocs.io/en/latest/block_library_reference.html).

This page is for the developers of this repository.

## Structure

There are two libraries, that are installed together:

- `BasicBlocks`, in `src`: low level blocks, written in C++. There is a folder for each category, with the classes of the blocks, a `.cpp` file that registers them for each data type, and a `.yaml` file with their description for the editor.
- `composed_blocks`, in `toolkit_composed_blocks_plugin`: high level blocks, written in Python. When a model is compiled, each one is replaced with one or more blocks of `BasicBlocks`.

To add a block, see [Adding a basic block](https://pysyslink.readthedocs.io/en/latest/contributing.html#adding-a-basic-block).

## Building and testing

The simplest way is to build all the components together, with [PySysLinkBaseBundle](https://github.com/PySysLink/PySysLinkBaseBundle#building-from-the-sources). To build only this one, PySysLinkBase and BlockTypeSupportsBasicCpp have to be installed:

```sh
cmake -S . -B build
cmake --build build
sudo cmake --install build
ctest --test-dir build --output-on-failure
```

The tests simulate each block with the installed engine, and compare the results with the expected ones. They need Python with `pytest` and `pysyslink-toolkit`.

## License

[Apache License, version 2.0](LICENSE)
