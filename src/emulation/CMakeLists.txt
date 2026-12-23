# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 The Reluva contributors

# reluva_emulation: running the original games' own code. x86/: a 32-bit
# x86 interpreter and JIT with stand-ins for Windows, DirectX, Aureal A3D
# and the Visual C++ runtimes (docs/common/x86/); x86/glide/: the Glide
# stand-in served to programs as glide.dll, glide2x.dll and glide3x.dll.
add_library(reluva_emulation STATIC
    x86/a3d.cpp
    x86/dciman.cpp
    x86/wing.cpp
    x86/a3d_echoes.cpp
    x86/a3d_geometry.cpp
    x86/a3d_interfaces.cpp
    x86/acm.cpp
    x86/avi_movie.cpp
    x86/cdaudio.cpp
    x86/joystick.cpp
    x86/com.cpp
    x86/com_values.cpp
    x86/cpu.cpp
    x86/cpu_cache.cpp
    x86/disasm.cpp
    x86/dplay.cpp
    x86/format.cpp
    x86/fpu.cpp
    x86/jit.cpp
    x86/mci.cpp
    x86/mci_string.cpp
    x86/mciwnd.cpp
    x86/media_libraries.cpp
    x86/media_needs.cpp
    x86/midi_out.cpp
    x86/mmx.cpp
    x86/msvcp60.cpp
    x86/msvcrt.cpp
    x86/multimedia_device.cpp
    x86/pokes.cpp
    x86/win32.cpp
    x86/win32_resources.cpp
    x86/win32_dialog.cpp
    x86/win32_files.cpp
    x86/win32_gdi.cpp
    x86/win32_registry.cpp
    x86/win32_system.cpp
    x86/win32_threads.cpp
    x86/win32_user.cpp
    x86/win32_midi.cpp
    x86/win32_mmio.cpp
    x86/mixer_device.cpp
    x86/play_sound.cpp
    x86/wave_out.cpp
    x86/directx/d3d5.cpp
    x86/directx/d3d6.cpp
    x86/directx/d3d7.cpp
    x86/directx/d3drm.cpp
    x86/directx/dd_kept.cpp
    x86/directx/ddraw.cpp
    x86/directx/dinput.cpp
    x86/directx/dmusic.cpp
    x86/directx/dmusic_files.cpp
    x86/directx/dmusic_performance.cpp
    x86/directx/dmusic_port.cpp
    x86/directx/dmusic_segment.cpp
    x86/directx/dshow.cpp
    x86/directx/dshow_graph.cpp
    x86/directx/dshow_window.cpp
    x86/directx/dsound.cpp
    x86/directx/eax.cpp
    x86/directx/interfaces.cpp
    x86/directx/formats.cpp
    x86/directx/gpu_raster.cpp
    x86/directx/legacy.cpp
    x86/directx/palettes.cpp
    x86/directx/raster.cpp
    x86/directx/sound3d.cpp
    x86/directx/retained_animation.cpp
    x86/directx/retained_frame.cpp
    x86/directx/retained_builder.cpp
    x86/directx/retained_files.cpp
    x86/directx/retained_functions.cpp
    x86/directx/retained_interfaces.cpp
    x86/directx/retained_interpolator.cpp
    x86/directx/retained_load.cpp
    x86/directx/retained_math.cpp
    x86/directx/retained_mesh.cpp
    x86/directx/retained_objects.cpp
    x86/directx/retained_render.cpp
    x86/directx/retained_save.cpp
    x86/directx/retained_texture.cpp
    x86/directx/retained_view.cpp
    x86/directx/retained_visuals.cpp
    x86/directx/retained_wrap.cpp
    x86/directx/surface.cpp
    x86/opengl/context.cpp
    x86/opengl/gl_draw.cpp
    x86/opengl/gl_evaluators.cpp
    x86/opengl/gl_extensions.cpp
    x86/opengl/gl_functions.cpp
    x86/opengl/gl_pixels.cpp
    x86/opengl/gl_state.cpp
    x86/opengl/gl_state_functions.cpp
    x86/opengl/gl_textures.cpp
    x86/opengl/gl_vertices.cpp
    x86/opengl/glu.cpp
    x86/opengl/glu_quadrics.cpp
    x86/opengl/glu_tessellator.cpp
    x86/opengl/polygon_regions.cpp
    x86/opengl/wgl.cpp
    x86/glide/glide2_x86.cpp
    x86/glide/glide21_x86.cpp
    x86/glide/glide3_x86.cpp
    x86/glide/glide_x86.cpp
    x86/glide/voodoo.cpp)
# graphics: the Glide stand-in's pipeline (src/graphics/glide/), which x86/glide/ serves to programs;
# video: the AVI decoder MCIWnd's movies play through.
target_link_libraries(reluva_emulation PUBLIC reluva_common reluva_audio reluva_graphics reluva_video PRIVATE reluva_image reluva_warnings)
