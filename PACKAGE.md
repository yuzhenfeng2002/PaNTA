# PaNTA for C++17

[PaNTA](https://github.com/yuzhenfeng2002/PaNTA) solves static traffic assignment at user equilibrium. The source package builds with your compiler and requires only the C++ standard library.

## Build from source

From the repository root, run the following with CMake 3.20 or newer. Replace `/path/to/prefix` with your installation directory.

```sh
cmake -S . -B out -DCMAKE_BUILD_TYPE=Release -DPANTA_BUILD_TESTS=ON
cmake --build out --config Release
ctest --test-dir out -C Release --output-on-failure
cmake --install out --config Release --prefix /path/to/prefix
```

Configure your project with `-DCMAKE_PREFIX_PATH=/path/to/prefix` and link your executable `app`.

```cmake
find_package(PaNTA 0.1 CONFIG REQUIRED)
target_link_libraries(app PRIVATE PaNTA::PaNTA)
```

## Install from GitHub Packages

The NuGet package is private. If you have access, configure the [GitHub NuGet feed](https://docs.github.com/en/packages/working-with-a-github-packages-registry/working-with-the-nuget-registry#installing-a-package) named `github` with the source `https://nuget.pkg.github.com/yuzhenfeng2002/index.json`. GitHub requires authentication with package read access.

For Visual Studio, select a native C++17 or newer project and run this in the Package Manager Console.

```powershell
Install-Package PaNTA -Version 0.1.0 -Source github
```

NuGet imports `build/native/PaNTA.targets` to add the header directory and compile the two source files.

### Use the NuGet package with CMake

With the NuGet CLI, download and unpack the source into `vendor/PaNTA`.

```sh
nuget install PaNTA -Version 0.1.0 -Source github -OutputDirectory vendor -ExcludeVersion
```

In your project, add the following after defining your executable `app`.

```cmake
add_subdirectory(vendor/PaNTA)
target_link_libraries(app PRIVATE PaNTA::PaNTA)
```

## Minimal example

```cpp
#include "path_newton.hpp"

int main() {
    path_newton::Network net{2, {{1,2,5,1}, {1,2,5,1}}, {{1,2,10}}};
    auto result = path_newton::solve(net);
    return result.converged ? 0 : 1;
}
```

This network splits ten units equally between two parallel links. For file input, use `path_newton::read_tntp(network_file, trips_file)`. The [API header](https://github.com/yuzhenfeng2002/PaNTA/blob/main/include/path_newton.hpp) describes the result fields and solver options.
