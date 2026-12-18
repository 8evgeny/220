# RawVideo

RawVideo receives the ball's RTP/MPEG-TS video stream over UDP, decodes its video
streams to 8-bit grayscale frames, and forwards them using the existing GOEN UDP
raw-video packet format. SRT is not used.

The input receives UDP datagrams on port `5016`. RTP payload type 33
(`MP2T/90000`) is relayed locally for decoding; every other datagram is forwarded
unchanged to the configured output address and port. Datagrams received from
`169.254.0.51` are forwarded unchanged to `169.254.0.3` instead; they bypass
RTP/video classification and use the configured output port.

Configure `config.ini` next to the executable:

```ini
[Input]
UDP_Port=5016
Video_Relay_Port=5017

[Output]
Address=127.0.0.1
UDP_Port=52515
```

`Input.Video_Relay_Port` is a local port reserved for the video decoder and must
differ from `Input.UDP_Port`. `Output.Address` and `Output.UDP_Port` are used for
both decoded raw-video datagrams and forwarded non-video UDP datagrams. Set them
to the receiving host's address and port.

The output uses a 12-byte little-endian service packet (`0x0200`) followed by
fixed 5120-byte video fragments (`0x0300`). Frames are grayscale, with channel
ID 4 for the TV stream (PID 256) and 3 for the thermal stream (PID 257). To
match the existing Terminal receiver, each decoded frame must fit in its
1920x1080 buffer and its pixel count must be divisible by 5120.

For the detailed packet path and routing rules, see
[Путь пакетов](Путь_пакетов.md).

Build on Linux with Qt 6 and FFmpeg development packages installed:

```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH="$HOME/Qt/6.7.3/gcc_64"
cmake --build build --parallel 4
```
