"%VULKAN_SDK%\Bin\slangc.exe" shader.slang -target spirv -profile spirv_1_4 -emit-spirv-directly -fvk-use-entrypoint-name -entry vertMain -entry fragMain -o slang.spv
"%VULKAN_SDK%\Bin\slangc.exe" shader2.slang -target spirv -profile spirv_1_4 -emit-spirv-directly -fvk-use-entrypoint-name -entry vertMain -entry fragMain -o slang2.spv
"%VULKAN_SDK%\Bin\slangc.exe" shaderpbr.slang -target spirv -profile spirv_1_4 -emit-spirv-directly -fvk-use-entrypoint-name -entry vertMain -entry fragMain -o pbr.spv
"%VULKAN_SDK%\Bin\slangc.exe" skybox.slang -target spirv -profile spirv_1_4 -emit-spirv-directly -fvk-use-entrypoint-name -entry vertMain -entry fragMain -o skybox.spv
"%VULKAN_SDK%\Bin\slangc.exe" pbr_normal.slang -target spirv -profile spirv_1_4 -emit-spirv-directly -fvk-use-entrypoint-name -entry vertMain -entry fragMain -o pbr_normal.spv
"%VULKAN_SDK%\Bin\slangc.exe" anime.slang -target spirv -profile spirv_1_4 -emit-spirv-directly -fvk-use-entrypoint-name -entry vertMain -entry fragMain -o anime.spv
"%VULKAN_SDK%\Bin\slangc.exe" anime.slang -DANIME_OUTLINE=1 -target spirv -profile spirv_1_4 -emit-spirv-directly -fvk-use-entrypoint-name -entry vertMain -entry fragMain -o anime_outline.spv
"%VULKAN_SDK%\Bin\slangc.exe" clouds.slang -DANIME_OUTLINE=1 -target spirv -profile spirv_1_4 -emit-spirv-directly -fvk-use-entrypoint-name -entry vertMain -entry fragMain -o clouds.spv

pause
