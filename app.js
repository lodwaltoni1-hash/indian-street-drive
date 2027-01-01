const dialog = document.getElementById("lightbox");
const lbImg = document.getElementById("lightbox-img");
const lbCaption = document.getElementById("lightbox-caption");

for (const btn of document.querySelectorAll(".shot-btn")) {
  btn.addEventListener("click", () => {
    const full = btn.getAttribute("data-full");
    const caption = btn.getAttribute("data-caption") || "";
    const thumb = btn.querySelector("img");
    if (!dialog || !lbImg || !lbCaption || !full) return;
    lbImg.src = full;
    lbImg.alt = thumb ? thumb.alt : caption;
    lbCaption.textContent = caption;
    dialog.showModal();
  });
}

if (dialog) {
  dialog.addEventListener("click", (event) => {
    if (event.target === dialog) {
      dialog.close();
    }
  });
}

const copyBtn = document.getElementById("copy-sha-btn");
const shaEl = document.getElementById("sha256-value");
const statusEl = document.getElementById("copy-status");

if (copyBtn && shaEl && statusEl) {
  copyBtn.addEventListener("click", async () => {
    const text = shaEl.textContent.trim();
    try {
      await navigator.clipboard.writeText(text);
      statusEl.textContent = "Copied";
    } catch {
      statusEl.textContent = "Copy manually";
    }
    setTimeout(() => {
      statusEl.textContent = "";
    }, 2200);
  });
}
