PerfPortSkeleton is a bare-bones CMake skeleton which can be used as a basis for building performance-portable applications using
Kokkos (https://github.com/kokkos/kokkos) and KTune (https://gitlab.jsc.fz-juelich.de/numeriqs-b2/ktune).

## Building

### CPU

```
mkdir build_cpu
cd build_cpu    
../scripts/configure_cpu.sh
make -j
```

### A100

```
mkdir build_gpu
cd build_gpu
../scripts/configure_a100.sh
make -j
```
