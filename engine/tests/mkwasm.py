"""Builds a WASM module that only imports functions of module "env" (each of type () -> ()), for the minimum engine tests."""


def module(names):
    imp = bytes([len(names)]) + b"".join(bytes([3]) + b"env" + bytes([len(n)]) + n.encode() + b"\x00\x00" for n in names)
    return b"\0asm\1\0\0\0" + b"\x01\x04\x01\x60\x00\x00" + b"\x02" + bytes([len(imp)]) + imp
