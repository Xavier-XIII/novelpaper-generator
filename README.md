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

Place the sdxl_generate.py into your home directory or wherever your openVINO environment is located

---

## 5. Build the C++ service

### Create `~/novelpaperManager.cpp`
Place the novelpaperManager.cpp in your home directory, and compile it inside the openVINO environment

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
