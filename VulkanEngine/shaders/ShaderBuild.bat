@REM  ..\..\ThirdParty\Vulkan\Bin\glslc shader.vert -o shader.vert.spv
@REM  ..\..\ThirdParty\Vulkan\Bin\glslc bones_model_shader.vert -o bones_model_shader.vert.spv
@REM  ..\..\ThirdParty\Vulkan\Bin\glslc shader.frag -o shader.frag.spv
..\..\ThirdParty\Vulkan\Bin\glslc text_shader.vert -o text_shader.vert.spv
..\..\ThirdParty\Vulkan\Bin\glslc text_shader.frag -o text_shader.frag.spv
..\..\ThirdParty\Vulkan\Bin\glslc HUD_shader.vert -o HUD_shader.vert.spv
..\..\ThirdParty\Vulkan\Bin\glslc HUD_shader.frag -o HUD_shader.frag.spv
..\..\ThirdParty\Vulkan\Bin\glslc general_3Dmodel_shader.vert -o general_3Dmodel_shader.vert.spv
..\..\ThirdParty\Vulkan\Bin\glslc general_3Dmodel_shader.frag -o general_3Dmodel_shader.frag.spv
..\..\ThirdParty\Vulkan\Bin\glslc post_process_shader.vert -o post_process_shader.vert.spv
..\..\ThirdParty\Vulkan\Bin\glslc post_process_shader.frag -o post_process_shader.frag.spv

@REM  Computer shader
..\..\ThirdParty\Vulkan\Bin\glslc boids_algorithm_computer_shader.comp -o boids_algorithm_computer_shader.comp.spv
..\..\ThirdParty\Vulkan\Bin\glslc boids_update_computer_shader.comp -o boids_update_computer_shader.comp.spv
pause