# pipeline

1. dump apk -> libil2cpp.so + global-metadata.dat
2. Il2CppDumper -> dump.cs -> note RVA
3. fill native/offsets.hpp
4. git push -> Actions builds libhack.so
5. MT Manager: add libhack.so into lib/arm64-v8a/, patch smali loadLibrary("hack")
6. sign apk, install
