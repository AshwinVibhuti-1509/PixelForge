# Build from source

Use a short local source folder with a C++17 compiler, CMake, Ninja and Python 3. Studio additionally requires a matching 64-bit Qt 6.2 or newer development kit with Widgets and Test. Each toolchain needs its own empty build directory. Run the following from the repository root.

## Ubuntu 24.04

The verified toolchain used GCC 13.3, Ninja 1.11.1, CMake 3.28.3 and Qt 6.4.2. The corresponding distribution packages are g++, cmake, ninja-build, python3, qt6-base-dev, qt6-base-dev-tools, qt6-qpa-plugins and fonts-dejavu-core. Xvfb and xauth were used for separate display checks. Use a graphical desktop session to launch Studio.

~~~sh
cmake -S . -B build-studio -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=g++ -DPIXELFORGE_BUILD_GUI=ON -DBUILD_TESTING=ON
cmake --build build-studio --parallel 2
ctest --test-dir build-studio --output-on-failure --no-tests=error
./build-studio/gui/pixelforge_gui samples/comparison/original.png
~~~

## Windows UCRT64

Use MSYS2 UCRT64 GCC and Qt 6 from the same prefix. The reviewed run used GCC 16.1, Qt 6.11.1 and Python 3.13 with CMake 3.31.6 and Ninja 1.12.1 from Visual Studio Build Tools. Run PowerShell with cmake, ctest and ninja on PATH. Adjust the prefix if needed. The short temporary directory below is important for the Unicode filename test. Choose an existing writable short directory or create one before running.

~~~powershell
$env:Path = "C:\msys64\ucrt64\bin;$env:Path"
$env:TEMP = (New-Item -ItemType Directory -Force -Path ".\temp").FullName
$env:TMP = $env:TEMP
cmake -S . -B build-win -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=C:/msys64/ucrt64/bin/g++.exe -DCMAKE_PREFIX_PATH=C:/msys64/ucrt64 -DPython3_EXECUTABLE=C:/msys64/ucrt64/bin/python.exe -DPIXELFORGE_BUILD_GUI=ON -DBUILD_TESTING=ON
cmake --build build-win --parallel 2
ctest --test-dir build-win --output-on-failure --no-tests=error
.\build-win\gui\pixelforge_gui.exe samples\comparison\original.png
~~~

Use the Qt platform plugins and libraries from that same installation. Offscreen tests and a manual GUI launch are different steps. Windows visual approval and clean-machine deployment verification remain open.

## CLI only

With the compiler and build tools on PATH, omit Qt by using the following configuration. On Windows use the UCRT64 environment above and append .exe to the command-line program.

~~~sh
cmake -S . -B build-cli -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=g++ -DPIXELFORGE_BUILD_GUI=OFF -DBUILD_TESTING=ON
cmake --build build-cli --parallel 2
ctest --test-dir build-cli --output-on-failure --no-tests=error
./build-cli/pixelforge --version
./build-cli/pixelforge edit samples/comparison/original.png new-vintage.png vintage
~~~

Choose a new output filename on every run. The CLI reports 0.4.2-dev. The desktop target reports 0.4.3-dev. The [verification summary](docs/VERIFICATION.md) records the tested scope.
