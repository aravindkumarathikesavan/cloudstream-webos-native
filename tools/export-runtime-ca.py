# SPDX-License-Identifier: GPL-3.0-or-later
"""Export the packaged runtime's trusted X.509 entries for the native HTTPS client."""
import base64
from pathlib import Path
import sys

with Path(sys.argv[1]).open("rb") as src:
    def read(n):
        data = src.read(n)
        if len(data) != n:
            raise ValueError("truncated JKS")
        return data

    def number(n=4):
        return int.from_bytes(read(n), "big")

    if (number(), number()) != (0xfeedfeed, 2):
        raise ValueError("expected JKS v2")
    pem = bytearray()
    for _ in range(number()):
        if number() != 2:
            raise ValueError("expected a trusted certificate")
        read(number(2))  # alias
        read(8)  # timestamp
        if read(number(2)) != b"X.509":
            raise ValueError("expected X.509")
        pem.extend(b"-----BEGIN CERTIFICATE-----\n")
        pem.extend(base64.encodebytes(read(number())))
        pem.extend(b"-----END CERTIFICATE-----\n")
    if not pem or len(src.read()) != 20:
        raise ValueError("invalid trust store")
    Path(sys.argv[2]).write_bytes(pem)
