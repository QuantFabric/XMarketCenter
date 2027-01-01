#include <stdio.h>
#include <stdlib.h>
#include "EtherFabric.hpp"

using namespace std;


#include "EFVICapture.hpp"

int main(int argc, char** argv)
{
	EFVICapture Capture;
    if(argc < 2)
    {
		printf("%s interface\n", argv[0]);
        printf("%s interface  multiaddr local_port local_ip\n", argv[0]);
		return -1;
	}
    bool ret = false;
    if(argc < 3)
    {
        ret = Capture.Init(argv[1], true);
    }
    else
    {
        ret = Capture.JoinMultiCast(argv[2], atoi(argv[3]), argv[4]);
        ret = Capture.Init(argv[1], false);
    }
    if(ret)
    {
        Capture.Run();
    }
	return 0;
}

// g++ -O3 -g -std=c++14 EFVICaptureTest.cpp -o EFVICapture -lciul1 -I.
// onload-8.0.2.51/src/tools/cplane/server.c:13:28: fatal error: sys/capability.h: No such file or directory
// sudo yum install libcap-devel libpcap-devel libpcap-dev
// [xtrader@XServer scripts]$ sudo sh onload_build
// mmakebuildtree: No kernel build at '/usr/src/kernels/3.10.0-1160.el7.x86_64'
// onload_build: FAILED: mmakebuildtree --driver -d x86_64_linux-3.10.0-1160.el7.x86_64
// sudo yum install "kernel-devel-uname-r == $(uname -r)"
/*
[xtrader@XServer ~]$ sudo ./EFVICapture p2p2
src mac: 44:4c:a8:68:60:45
des mac: 01:00:5e:08:00:12
tos         : 00
total length: 336(0x150)
id          : 2720(0xaa0)
segment flag: 16384(0x4000)
ttl         : fa
protocol    : 11
check       : 51876(0xcaa4)
src ip      : 172.24.22.37
des ip      : 232.8.0.18
protocol    : UDP
src port    : 22111
des port    : 22110
appinfo     :
054C000000005902008C714500080120000000002439002C5453323330330000000000
000000000000000000000000000000000000000031353A30363A303100000003202432
00404059351EB851EB8540593666666666664059351EB851EB857FEFFFFFFFFFFFFF40
59551EB851EB854059151EB851EB857FEFFFFFFFFFFFFF7FEFFFFFFFFFFFFF2433001C
5D592D667F6671661500134550A0998495000B00499023000500030024340018595922
70B6D7193D11000F054D593D666F66616605000309243500185959221EAD51F8851100
0F1F4D593FCCC5CCCBCD0500033224360018595921B844EB961F11000F1A4D593C0A34
70A4D705000323243700185959237AF447BD1411000F414D593F28FCC2885C05000096
243800185959205C3DF5D18F11000F3C4D593CAE1D7AE64805000096

full packet :

01 00 5E 08 00 12 44 4C A8 68 60 45 08 00 45 00       ..^...DL.h`E..E.
01 50 0A A0 40 00 FA 11 CA A4 AC 18 16 25 E8 08       .P..@........%..
00 12 56 5F 56 5E 01 3C A1 43 05 4C 00 00 00 00       ..V_V^.<.C.L....
59 02 00 8C 71 45 00 08 01 20 00 00 00 00 24 39       Y...qE... ....$9
00 2C 54 53 32 33 30 33 00 00 00 00 00 00 00 00       .,TS2303........
00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00       ................
00 31 35 3A 30 36 3A 30 31 00 00 00 03 20 24 32       .15:06:01.... $2
00 40 40 59 35 1E B8 51 EB 85 40 59 36 66 66 66       .@@Y5..Q..@Y6fff
66 66 40 59 35 1E B8 51 EB 85 7F EF FF FF FF FF       ff@Y5..Q......
FF FF 40 59 55 1E B8 51 EB 85 40 59 15 1E B8 51       ..@YU..Q..@Y...Q
EB 85 7F EF FF FF FF FF FF FF 7F EF FF FF FF FF       ............
FF FF 24 33 00 1C 5D 59 2D 66 7F 66 71 66 15 00       ..$3..]Y-fqf..
13 45 50 A0 99 84 95 00 0B 00 49 90 23 00 05 00       .EP.......I.#...
03 00 24 34 00 18 59 59 22 70 B6 D7 19 3D 11 00       ..$4..YY"p...=..
0F 05 4D 59 3D 66 6F 66 61 66 05 00 03 09 24 35       ..MY=fofaf....$5
00 18 59 59 22 1E AD 51 F8 85 11 00 0F 1F 4D 59       ..YY"..Q......MY
3F CC C5 CC CB CD 05 00 03 32 24 36 00 18 59 59       ?........2$6..YY
21 B8 44 EB 96 1F 11 00 0F 1A 4D 59 3C 0A 34 70       !.D.......MY<.4p
A4 D7 05 00 03 23 24 37 00 18 59 59 23 7A F4 47       .....#$7..YY#z.G
BD 14 11 00 0F 41 4D 59 3F 28 FC C2 88 5C 05 00       .....AMY?(...\..
00 96 24 38 00 18 59 59 20 5C 3D F5 D1 8F 11 00       ..$8..YY \=.....
0F 3C 4D 59 3C AE 1D 7A E6 48 05 00 00 96             .<MY<..z.H....


src mac: 44:4c:a8:68:60:45
des mac: 01:00:5e:08:00:13
tos         : 00
total length: 336(0x150)
id          : 24330(0x5f0a)
segment flag: 16384(0x4000)
ttl         : fa
protocol    : 11
check       : 30008(0x7538)
src ip      : 172.24.23.38
des ip      : 232.8.0.19
protocol    : UDP
src port    : 23111
des port    : 23110
appinfo     :
054C000000005902008C714500080120000000002439002C5453323330330000000000
000000000000000000000000000000000000000031353A30363A303100000003202432
00404059351EB851EB8540593666666666664059351EB851EB857FEFFFFFFFFFFFFF40
59551EB851EB854059151EB851EB857FEFFFFFFFFFFFFF7FEFFFFFFFFFFFFF2433001C
5D592D667F6671661500134550A0998495000B00499023000500030024340018595922
70B6D7193D11000F054D593D666F66616605000309243500185959221EAD51F8851100
0F1F4D593FCCC5CCCBCD0500033224360018595921B844EB961F11000F1A4D593C0A34
70A4D705000323243700185959237AF447BD1411000F414D593F28FCC2885C05000096
243800185959205C3DF5D18F11000F3C4D593CAE1D7AE64805000096

full packet :

01 00 5E 08 00 13 44 4C A8 68 60 45 08 00 45 00       ..^...DL.h`E..E.
01 50 5F 0A 40 00 FA 11 75 38 AC 18 17 26 E8 08       .P_.@...u8...&..
00 13 5A 47 5A 46 01 3C 98 71 05 4C 00 00 00 00       ..ZGZF.<.q.L....
59 02 00 8C 71 45 00 08 01 20 00 00 00 00 24 39       Y...qE... ....$9
00 2C 54 53 32 33 30 33 00 00 00 00 00 00 00 00       .,TS2303........
00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00       ................
00 31 35 3A 30 36 3A 30 31 00 00 00 03 20 24 32       .15:06:01.... $2
00 40 40 59 35 1E B8 51 EB 85 40 59 36 66 66 66       .@@Y5..Q..@Y6fff
66 66 40 59 35 1E B8 51 EB 85 7F EF FF FF FF FF       ff@Y5..Q......
FF FF 40 59 55 1E B8 51 EB 85 40 59 15 1E B8 51       ..@YU..Q..@Y...Q
EB 85 7F EF FF FF FF FF FF FF 7F EF FF FF FF FF       ............
FF FF 24 33 00 1C 5D 59 2D 66 7F 66 71 66 15 00       ..$3..]Y-fqf..
13 45 50 A0 99 84 95 00 0B 00 49 90 23 00 05 00       .EP.......I.#...
03 00 24 34 00 18 59 59 22 70 B6 D7 19 3D 11 00       ..$4..YY"p...=..
0F 05 4D 59 3D 66 6F 66 61 66 05 00 03 09 24 35       ..MY=fofaf....$5
00 18 59 59 22 1E AD 51 F8 85 11 00 0F 1F 4D 59       ..YY"..Q......MY
3F CC C5 CC CB CD 05 00 03 32 24 36 00 18 59 59       ?........2$6..YY
21 B8 44 EB 96 1F 11 00 0F 1A 4D 59 3C 0A 34 70       !.D.......MY<.4p
A4 D7 05 00 03 23 24 37 00 18 59 59 23 7A F4 47       .....#$7..YY#z.G
BD 14 11 00 0F 41 4D 59 3F 28 FC C2 88 5C 05 00       .....AMY?(...\..
00 96 24 38 00 18 59 59 20 5C 3D F5 D1 8F 11 00       ..$8..YY \=.....
0F 3C 4D 59 3C AE 1D 7A E6 48 05 00 00 96             .<MY<..z.H....
*/