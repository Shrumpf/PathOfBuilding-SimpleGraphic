set(VCPKG_TARGET_ARCHITECTURE arm64)
set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_LIBRARY_LINKAGE static)
set(VCPKG_CMAKE_SYSTEM_NAME Darwin)
set(VCPKG_OSX_ARCHITECTURES arm64)
set(VCPKG_OSX_DEPLOYMENT_TARGET 12.0)

# GLFW loads EGL/GLES at runtime via dlopen("libEGL.dylib"), matching the
# libEGL.dll/libGLESv2.dll pair shipped on Windows, so ANGLE must be shared.
# LuaJIT must be shared too (lua51.dll on Windows): the host and every Lua
# module operate on the same lua_State, so they have to link one common copy
# instead of each embedding their own.
if(PORT STREQUAL "angle" OR PORT STREQUAL "luajit")
	set(VCPKG_LIBRARY_LINKAGE dynamic)
endif()
