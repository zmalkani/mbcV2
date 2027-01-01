const get = id => document.getElementById(id);
const board = get("board");
const state = get("state");
const download = get("download");
let selection = 0;

async function selectBoard() {
  const current = ++selection;
  const devkit = board.value === "devkit";
  get("hint").textContent = devkit
    ? "ESP32-WROOM-32 with an external ILI9341 display and separate touch bus."
    : "ESP32-2432S028R · " + (board.value === "cyd" ? "Original ILI9341 panel." : "ST7789 revision only. Check the panel label.");
  get("pins").textContent = devkit
    ? "TFT SCK 18, MOSI 23, MISO 19, CS 5, DC 16, RST 17. Touch CLK 25, DIN 32, DO 34, CS 33. Backlight enable 21."
    : "Uses the onboard screen, touch controller and backlight. No additional display wiring required.";
  get("installer").replaceChildren();
  download.hidden = true;
  state.hidden = false;
  state.textContent = "Checking firmware…";
  const manifest = new URL(board.value + ".json", location.href);
  try {
    const response = await fetch(manifest, {cache: "no-cache"});
    if (!response.ok) throw Error();
    const info = await response.json();
    if (current !== selection) return;
    download.href = new URL(info.builds[0].parts[0].path, manifest);
    download.textContent = "Download " + info.version + " · .bin ↓";
    download.hidden = false;
  } catch {
    if (current === selection) state.textContent = "Firmware unavailable. Reload or check the latest GitHub build.";
    return;
  }
  if (!window.isSecureContext || !navigator.serial) {
    state.textContent = "USB access requires Web Serial. Open this page over HTTPS in desktop Chrome or Edge.";
    return;
  }
  try {
    await import("https://unpkg.com/esp-web-tools@10/dist/web/install-button.js?module");
    if (current !== selection) return;
    const installer = document.createElement("esp-web-install-button");
    installer.setAttribute("manifest", manifest.href);
    const button = document.createElement("button");
    button.slot = "activate";
    button.textContent = "Connect via USB";
    installer.append(button);
    get("installer").append(installer);
    state.hidden = true;
  } catch {
    if (current === selection) state.textContent = "Couldn’t load ESP Web Tools. Check your connection and reload.";
  }
}

board.addEventListener("change", selectBoard);
selectBoard();
