import gc
from optimum.intel.openvino import OVStableDiffusionXLPipeline

model_id = "stabilityai/stable-diffusion-xl-base-1.0"
local_model_dir = "./sdxl_ov_fp16"

print("Exporting int8 SDXL model to OpenVINO FP16 (CPU only)...")
pipeline = OVStableDiffusionXLPipeline.from_pretrained(
    model_id,
    export=True,
    device="CPU",
    compile=False,
    ov_config={"INFERENCE_PRECISION_HINT": "f16"}
)

# Lock resolution to 768x768 before saving
pipeline.reshape(batch_size=1, height=768, width=768, num_images_per_prompt=1)

print(f"Saving int8 FP16 model to {local_model_dir}...")
pipeline.save_pretrained(local_model_dir)

del pipeline
gc.collect()
print("SDXL conversion complete!")
