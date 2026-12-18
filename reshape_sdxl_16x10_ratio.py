from optimum.intel.openvino import OVStableDiffusionXLPipeline

# Point this to your existing converted folder (e.g., "./sdxl_ov_fp16" or "./sdxl_ov_int8_768")
source_dir = "./sdxl_ov_fp16"
target_dir = "./sdxl_ov_int8_1024x640"

print("Loading existing local OpenVINO model...")
pipeline = OVStableDiffusionXLPipeline.from_pretrained(source_dir, device="CPU", compile=False)

# Reshape to exact 16:10 (1920x1200 aspect ratio)
pipeline.reshape(batch_size=1, height=640, width=1024, num_images_per_prompt=1)

print(f"Saving 16:10 model to {target_dir}...")
pipeline.save_pretrained(target_dir)
print("Done!")
