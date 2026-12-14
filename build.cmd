@echo off
call "%~dp0env.cmd"
cmake -S . -B build -G Ninja -DLLMB_OUTPUT=app -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=%QT% || exit /b 1
cmake --build build --target manifold glslang-standalone -j 10 || exit /b 1
cargo build --release --offline || exit /b 1
copy /Y target\release\llmblend.exe app\ || exit /b 1
for %%F in (Core Gui Widgets) do copy /Y "%QT%\bin\Qt6%%F.dll" app\
copy /Y "%QT%\plugins\platforms\qwindows.dll" app\platforms\
if exist optional.cmake cmake --build build -j 8
