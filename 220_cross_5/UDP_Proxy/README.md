# UDP_Proxy

UDP_Proxy receives RTP/MPEG-TS video, decodes it and sends frames in the RAW
video protocol. TV frames are converted to grayscale `1280x1024` and IR frames
to grayscale `640x480`, both with 8-bit pixels.

Non-video UDP datagrams are forwarded unchanged to the configured output
address. RTP/MPEG-TS datagrams are sent to the local decoder and are not
forwarded in their original form. The proxy uses one input UDP socket; decoded
video is passed to FFmpeg through an in-memory stream, without an additional
UDP forwarding port. The console continuously reports the number of video and
other input datagrams processed by the proxy.

Set `Video/ConvertToRaw=false` in `config.ini` to disable RAW conversion. In
that mode all UDP datagrams, including RTP/MPEG-TS video, are forwarded
unchanged to the configured output address.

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
