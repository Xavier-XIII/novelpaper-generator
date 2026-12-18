import os

from optimum.intel.openvino import OVStableDiffusionPipeline

model_id = "stable-diffusion-v1-5/stable-diffusion-v1-5"
local_model_dir = "./sd15_openvino_512"

print("Loading and compiling model to iGPU...")

if os.path.exists(local_model_dir):
    # Fast path: Load pre-converted OpenVINO IR model directly (no TracerWarnings)
    pipeline = OVStableDiffusionPipeline.from_pretrained(local_model_dir, device="GPU")
else:
    # First run: Export from PyTorch, reshape, and save to disk for future runs
    print("Model parameter changes detected: Converting and caching model locally...")
    pipeline = OVStableDiffusionPipeline.from_pretrained(model_id, export=True, device="GPU", compile=False)
    pipeline.reshape(batch_size=1, height=512, width=512, num_images_per_prompt=1)
    pipeline.save_pretrained(local_model_dir)
    pipeline.compile()

prompt = "irregular speading detailed red electric arc, black backround"
print("Generating image...")
image = pipeline(prompt, num_inference_steps=20).images[0]

image.save("output_sd1p5.png")
print("Done! Image saved as output_igpu.png")

'''
from optimum.intel.openvino import OVStableDiffusionPipeline

# Load and convert standard SD 1.5 to OpenVINO
model_id = "stable-diffusion-v1-5/stable-diffusion-v1-5"
print("Loading and compiling model to iGPU...")

# 'GPU' targets your Intel Iris Xe iGPU
pipeline = OVStableDiffusionPipeline.from_pretrained(model_id, export=True, device="GPU")

# Statically reshape the model to 512x512 to significantly speed up OpenVINO execution
pipeline.reshape(batch_size=1, height=512, width=512, num_images_per_prompt=1)
pipeline.compile()

prompt = "Powerful red electric arc, detailed spreading, multiple smaller arcs, angular, bright red coloring, backround irregular dark black"
print("Generating image...")
image = pipeline(prompt, num_inference_steps=20).images[0]

image.save("output_igpu.png")
print("Done! Image saved as output_igpu.png")
'''
