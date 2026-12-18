import gc
from optimum.intel.openvino import OVStableDiffusionXLPipeline

model_id = "stabilityai/stable-diffusion-xl-base-1.0"
local_model_dir = "./sdxl_ov_int8_1024x640"

print("Exporting & quantizing SDXL to 8-bit OpenVINO IR (CPU only)...")
pipeline = OVStableDiffusionXLPipeline.from_pretrained(
    model_id,
    export=True,
    device="CPU",
    compile=False,
    load_in_8bit=True
)

# Lock resolution to exact 16:10 (1920x1200 aspect ratio)
pipeline.reshape(batch_size=1, height=640, width=1024, num_images_per_prompt=1)

print(f"Saving converted model to {local_model_dir}...")
pipeline.save_pretrained(local_model_dir)

del pipeline
gc.collect()
print("SDXL conversion complete!")
