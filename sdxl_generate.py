import gc
import sys
import os
import subprocess
from PIL import Image
from optimum.intel.openvino import OVStableDiffusionXLPipeline

local_model_dir = "./sdxl_ov_int8_1024x640"
upscaler_dir = os.path.expanduser("~/realesrgan")
upscaler_bin = os.path.join(upscaler_dir, "realesrgan-ncnn-vulkan")

print("Loading 8-bit 16:10 SDXL model onto iGPU...")
pipeline = OVStableDiffusionXLPipeline.from_pretrained(local_model_dir, device="GPU")

prompt = sys.argv[1] if len(sys.argv) > 1 else "realistic christmas tree with colofurl decorations, backround fireplace in a living room"
#"Powerful red electric arc, realistic detailed spreading, multiple smaller arcs, angular, bright red coloring, background irregular dark black"

print("Generating 1024x640 base image...")
image = pipeline(
    prompt,
    height=640,
    width=1024,
    num_inference_steps=20
).images[0]

raw_path = os.path.abspath("temp_1024x640.png")
upscaled_4x_path = os.path.abspath("temp_4096x2560.png")
final_path = sys.argv[2] if len(sys.argv) > 2 else os.path.abspath("wallpaper_1920x1200.png")


image.save(raw_path)

# Free SDXL from shared RAM before starting Vulkan upscaling
del pipeline
gc.collect()

print("Upscaling 4x on iGPU with Real-ESRGAN...")
subprocess.run(
    [
        upscaler_bin,
        "-i", raw_path,
        "-o", upscaled_4x_path,
        "-n", "realesrgan-x4plus",
        "-s", "4",
        "-t", "256",
        "-g", "0"
    ],
    cwd=upscaler_dir,
    check=True
)

# Downsample 4096x2560 -> exact 1920x1200 and clean up temp files
with Image.open(upscaled_4x_path) as up_img:
    final_img = up_img.resize((1920, 1200), resample=Image.Resampling.LANCZOS)
    final_img.save(final_path)

os.remove(raw_path)
os.remove(upscaled_4x_path)
print(f"Done! Final 1920x1200 wallpaper saved as {final_path}")
