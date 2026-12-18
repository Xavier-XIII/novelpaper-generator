NovelPaper-Generator (with OpenVINO SDXL + Real-ESRGAN)

Its an automated local wallpaper generator tailored for Fedora KDE on Intel iGPUs with at least 16gb of system ram availble. It runs 8-bit compressed SDXL 1024x640, then upscales it 4x with real-ESRGAN, then downsamples to 1920x1200, and sets the result as your KDE desktop wallpaper on a scheduled prompt.

How to setup:

First make sure your display drivers are up to date, then

### Create Python Virtual Environment & Install OpenVINO
```bash
python3 -m venv ~/openvino_env
source ~/openvino_env/bin/activate
pip install --upgrade pip
pip install optimum[openvino] diffusers transformers accelerate pillow
```

---

## 2. Install Real-ESRGAN Vulkan Upscaler

Download the portable Linux binary (`v0.2.5.0`) into `~/realesrgan`:
```bash
mkdir -p ~/realesrgan && cd ~/realesrgan
curl -fLO https://github.com
unzip realesrgan-ncnn-vulkan-20220424-ubuntu.zip
chmod +x realesrgan-ncnn-vulkan
cd ~
```
*(Keep the extracted `models/` directory inside `~/realesrgan/` alongside the binary.)*

---

## 3. Convert & Reshape SDXL (One-Time Setup)

On a 16GB shared-RAM laptop, converting SDXL requires ~12–13GB of RAM and ~8GB of temporary disk space.

### Step 3A: Create `~/convert_sdxl.py`
Place the convert_sdxl.py into your home directory or wherever your openVINO environment is located

### Step 3B: Unload GUI & Run Conversion
Fedora mounts `/tmp` in RAM (`tmpfs`), so redirect `TMPDIR` to your SSD, and temporarily unload your display manager so conversion has maximum RAM headroom (if you have more than 16gb, you may not need to unload your display manager, so skip 1. 2. and 5.):

1. Switch to a text console (**`Ctrl + Alt + F3`**) and log in.
2. Stop the GUI session:
   ```bash
   sudo systemctl stop display-manager.service
   ```
3. Run conversion using SSD temp storage:
   ```bash
   source ~/openvino_env/bin/activate
   mkdir -p ~/tmp_ov
   TMPDIR=~/tmp_ov python ~/convert_sdxl.py
   ```
4. Clean up temporary conversion files and Hugging Face cache:
   ```bash
   rm -rf ~/tmp_ov
   rm -rf ~/.cache/huggingface/hub/models--stabilityai--stable-diffusion-xl-base-1.0
   ```
5. Restart your KDE desktop:
   ```bash
   sudo systemctl start display-manager.service
   ```

---

## 4. Create the Generation & Upscaling Script (`~/sdxl_generate.py`)

```python
import gc
import os
import subprocess
import sys
import warnings
import logging
from PIL import Image

warnings.filterwarnings("ignore")
os.environ["TRANSFORMERS_VERBOSITY"] = "error"
os.environ["DIFFUSERS_VERBOSITY"] = "error"
logging.getLogger("openvino").setLevel(logging.ERROR)

from optimum.intel.openvino import OVStableDiffusionXLPipeline

local_model_dir = os.path.expanduser("~/sdxl_ov_int8_1024x640")
upscaler_dir = os.path.expanduser("~/realesrgan")
upscaler_bin = os.path.join(upscaler_dir, "realesrgan-ncnn-vulkan")

prompt = sys.argv[1] if len(sys.argv) > 1 else "Powerful red electric arc, detailed spreading, multiple smaller arcs, angular, bright red coloring, background irregular dark black"
final_path = os.path.abspath(sys.argv[2]) if len(sys.argv) > 2 else os.path.abspath("wallpaper_1920x1200.png")

print("Loading 8-bit 16:10 SDXL model onto iGPU...")
pipeline = OVStableDiffusionXLPipeline.from_pretrained(local_model_dir, device="GPU")

print("Generating 1024x640 base image...")
image = pipeline(
    prompt,
    height=640,
    width=1024,
    num_inference_steps=20
).images[0]

raw_path = os.path.abspath("temp_1024x640.png")
upscaled_4x_path = os.path.abspath("temp_4096x2560.png")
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

# Downsample 4096x2560 -> exact 1920x1200 and remove temp files
with Image.open(upscaled_4x_path) as up_img:
    final_img = up_img.resize((1920, 1200), resample=Image.Resampling.LANCZOS)
    final_img.save(final_path)

os.remove(raw_path)
os.remove(upscaled_4x_path)
print(f"Done! Saved to {final_path}")
```

---

## 5. Build the C++ service

### Create `~/novelpaperManager.cpp`
Place the novelpaperManager.cpp in your home directory, and compile it inside the openVINO environment

### Compile to `~/.local/bin/wallpaper-manager`
```bash
mkdir -p ~/.local/bin
g++ -O2 -std=c++17 ~/novelpaperManager.cpp -o ~/.local/bin/wallpaper-manager
```

---

## 6. Configure the Systemd User Service & Timer

Create the user systemd directory:
```bash
mkdir -p ~/.config/systemd/user
```

### Create `~/.config/systemd/user/wallpaper-gen.service`
```ini
[Unit]
Description=AI Wallpaper Generator Prompt

[Service]
Type=oneshot
WorkingDirectory=%h
ExecStart=%h/.local/bin/wallpaper-manager
```

### Create `~/.config/systemd/user/wallpaper-gen.timer`
```ini
[Unit]
Description=Trigger AI Wallpaper Prompt Daily

[Timer]
OnCalendar=daily
Persistent=true

[Install]
WantedBy=timers.target
```
*(Change `OnCalendar=daily` to `OnCalendar=weekly` for weekly prompts.)*

### Enable & Test
```bash
systemctl --user import-environment DISPLAY WAYLAND_DISPLAY XDG_CURRENT_DESKTOP
systemctl --user daemon-reload
systemctl --user enable --now wallpaper-gen.timer
```

* **To test manually right now:** `systemctl --user start wallpaper-gen.service`
* **To check next scheduled run:** `systemctl --user list-timers`
