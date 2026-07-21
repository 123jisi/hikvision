# Thermal Test Sequence v1

`temperature.tseq` is the stable boundary between vendor-specific acquisition
and vendor-independent offline processing. All integers are little-endian.

## File header (128 bytes)

| Offset | Type | Meaning |
|---:|---|---|
| 0 | char[8] | `TSEQV1\0\0` |
| 8 | uint32 | header bytes, 128 |
| 12 | uint32 | version, 1 |
| 16 | uint32 | matrix width |
| 20 | uint32 | matrix height |
| 24 | int32 | one stored unit in milli-Celsius, currently 100 |
| 28 | int32 | invalid stored value, currently -32768 |
| 32 | uint64 | session creation Unix time in nanoseconds |
| 40 | byte[88] | reserved, zero |

## Frame record

Each record is a 64-byte header followed by `width * height * 2` bytes of
row-major signed int16 temperature samples.

| Offset | Type | Meaning |
|---:|---|---|
| 0 | uint32 | `FRAM` magic |
| 4 | uint32 | frame header bytes, 64 |
| 8 | uint32 | flags |
| 12 | uint32 | payload bytes |
| 16 | uint64 | standard sequence number |
| 24 | uint64 | host monotonic time, ns |
| 32 | uint64 | host Unix time, ns |
| 40 | int64 | vendor/source frame number, or -1 |
| 48 | int64 | vendor/source timestamp, or -1 |
| 56 | uint32 | CRC-32 of the payload |
| 60 | uint32 | reserved |

Flags: bit 0 means parsed frame, bit 1 means a source-frame gap was observed
before this frame, and bit 2 means the Hikvision stream-8 header magic matched.

Temperature in Celsius is `stored_value * unit_millicelsius / 1000`. Vendor
raw data and vendor previews are evidence attachments and are not part of this
cross-vendor contract.
