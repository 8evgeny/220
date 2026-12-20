# UDP_Proxy

UDP_Proxy is a transparent UDP forwarder. It receives datagrams on the input
port and sends every datagram unchanged to the configured output address and
port. No source filtering, decoding, or application-level parsing is performed;
RTP headers are inspected only to classify packets in the counters.

The proxy prints live counters for successfully forwarded video, new-protocol
control, and other packets. A video packet is identified as an RTP version 2
datagram with MPEG-TS payload type 33. A control packet is identified by a
descriptor supported by the new UDP protocol.

Configure `config.ini` next to the executable:

```ini
[Input]
UDP_Port=5016

[Output]
Address=169.254.0.3
UDP_Port=5016
```

Build on Linux with Qt 6:

```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH="$HOME/Qt/6.7.3/gcc_64"
cmake --build build --parallel 4
```
