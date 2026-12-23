# UDP_Proxy

UDP_Proxy receives RTP/MPEG-TS video and forwards it to the terminal unchanged
by default. This preserves the colour TV MPEG stream used by the legacy
protocol and the grayscale MPEG stream used by the new protocol.

When RAW output is required, set `Video/ConvertToRaw=true`. The proxy then
decodes the video and sends TV frames as grayscale `1280x1024` and IR frames
as grayscale `640x480`, both with 8-bit pixels.

Non-video UDP datagrams are forwarded unchanged to the configured output
address. RTP/MPEG-TS datagrams are sent to the local decoder and are not
forwarded in their original form. The proxy uses one input UDP socket; decoded
video is passed to FFmpeg through an in-memory stream, without an additional
UDP forwarding port. The console continuously reports the number of video and
other input datagrams processed by the proxy.

Set `Video/ConvertToRaw=false` in `config.ini` to disable RAW conversion. In
that mode all UDP datagrams, including RTP/MPEG-TS video, are forwarded
unchanged to the configured output address.

RAW output is uncompressed grayscale. A `1280x1024` frame is 1,310,720 bytes,
so 50 FPS requires about 524 Mbit/s before UDP/IP overhead. The proxy no longer
adds an artificial inter-burst delay when sending RAW fragments; the achievable
FPS is therefore limited mainly by the source decoder, CPU, NIC and receiver.
For H.265, the proxy selects FFmpeg's `hevc_rkmpp` decoder when it is available
and transfers the decoded DRM frame to system memory before grayscale conversion.
If that decoder is absent, it logs a warning and uses software decoding. For
sustained 50 FPS, use a wired gigabit link and a Rockchip FFmpeg build with
MPP enabled; MPP does not reduce the RAW network bandwidth.

Configure `config.ini` next to the executable:

```ini
[Input]
UDP_Port=52516

[Output]
Address=169.254.0.3
UDP_Port=52516
```

Build on Linux with Qt 6:

```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH="$HOME/Qt/6.7.3/gcc_64"
cmake --build build --parallel 4
```
