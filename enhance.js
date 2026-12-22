/* =============================================================================
   ParkEase — Enhancement JS
   (Toast system, animated counters, vehicle picker, confetti, live clock)
   ============================================================================= */

// ── Toast Notification System ──────────────────────────────────────────────────
(function () {
    function getContainer() {
        let c = document.getElementById("toast-container");
        if (!c) {
            c = document.createElement("div");
            c.id = "toast-container";
            document.body.appendChild(c);
        }
        return c;
    }

    const ICONS = { success: "✅", error: "❌", warning: "⚠️", info: "ℹ️" };
    const TITLES = { success: "Success", error: "Error", warning: "Warning", info: "Info" };

    window.showToast = function (message, type = "info", title = "") {
        const container = getContainer();
        const toast = document.createElement("div");
        toast.className = `toast ${type}`;

        const displayTitle = title || TITLES[type] || "Notice";

        toast.innerHTML = `
            <span class="toast-icon">${ICONS[type] || "ℹ️"}</span>
            <div class="toast-body">
                <div class="toast-title">${displayTitle}</div>
                <div class="toast-msg">${message}</div>
            </div>
            <button class="toast-close" onclick="this.parentElement.remove()">✕</button>
            <div class="toast-progress"></div>
        `;

        container.appendChild(toast);

        // Auto-remove after 4s
        setTimeout(() => {
            toast.classList.add("hiding");
            setTimeout(() => toast.remove(), 350);
        }, 4000);
    };

    // Override showMessage to also show a toast
    const _origShowMsg = window.showMessage;
    window.showMessage = function (text, isError = false) {
        if (_origShowMsg) _origShowMsg(text, isError);
        window.showToast(text, isError ? "error" : "success");
    };
})();

// ── Live Clock ─────────────────────────────────────────────────────────────────
function startLiveClock(elementId) {
    const el = document.getElementById(elementId);
    if (!el) return;
    function tick() {
        const now = new Date();
        el.textContent = now.toLocaleTimeString("en-IN", {
            hour: "2-digit", minute: "2-digit", second: "2-digit", hour12: true
        });
    }
    tick();
    setInterval(tick, 1000);
}

// ── Animated Number Counter ────────────────────────────────────────────────────
function animateCounter(el, target, duration = 800) {
    if (!el) return;
    const start = parseInt(el.textContent) || 0;
    if (start === target) return;
    const startTime = performance.now();
    function update(now) {
        const elapsed = now - startTime;
        const progress = Math.min(elapsed / duration, 1);
        // Ease-out cubic
        const eased = 1 - Math.pow(1 - progress, 3);
        el.textContent = Math.round(start + (target - start) * eased);
        if (progress < 1) requestAnimationFrame(update);
    }
    requestAnimationFrame(update);
}

// ── Vehicle Type Card Picker ───────────────────────────────────────────────────
function initVehicleTypePicker() {
    const selectEl = document.getElementById("vehicleType");
    if (!selectEl) return;

    const wrapper = selectEl.closest(".form-group");
    if (!wrapper) return;

    // Hide the original select
    selectEl.style.display = "none";

    const vehicles = [
        { value: "Car",   icon: "🚗", label: "Car",  sub: "Sedan / Hatchback" },
        { value: "SUV",   icon: "🚙", label: "SUV",  sub: "SUV / Compact SUV" },
        { value: "Bike",  icon: "🏍️", label: "Bike", sub: "Two Wheeler" },
        { value: "Other", icon: "🚐", label: "Other",sub: "Van / Commercial" },
    ];

    const grid = document.createElement("div");
    grid.className = "vehicle-type-grid";

    vehicles.forEach(v => {
        const card = document.createElement("div");
        card.className = "vehicle-type-card";
        card.innerHTML = `
            <span class="vtc-icon">${v.icon}</span>
            <span class="vtc-label">${v.label}</span>
            <span class="vtc-sub">${v.sub}</span>
        `;
        card.addEventListener("click", () => {
            document.querySelectorAll(".vehicle-type-card").forEach(c => c.classList.remove("selected"));
            card.classList.add("selected");
            selectEl.value = v.value;
            selectEl.dispatchEvent(new Event("change"));
        });
        grid.appendChild(card);
    });

    wrapper.appendChild(grid);
}

// ── Confetti Burst ─────────────────────────────────────────────────────────────
function launchConfetti(count = 80) {
    const colors = ["#3b82f6","#22c55e","#f59e0b","#ef4444","#8b5cf6","#06b6d4","#ec4899"];
    for (let i = 0; i < count; i++) {
        const piece = document.createElement("div");
        piece.className = "confetti-piece";
        piece.style.cssText = `
            left: ${Math.random() * 100}vw;
            width: ${6 + Math.random() * 8}px;
            height: ${6 + Math.random() * 8}px;
            background: ${colors[Math.floor(Math.random() * colors.length)]};
            animation-duration: ${1.5 + Math.random() * 2}s;
            animation-delay: ${Math.random() * 0.5}s;
            border-radius: ${Math.random() > 0.5 ? "50%" : "2px"};
        `;
        document.body.appendChild(piece);
        piece.addEventListener("animationend", () => piece.remove());
    }
}

// ── Floating Particles Background ─────────────────────────────────────────────
function initParticles(containerId, count = 15) {
    const container = document.getElementById(containerId);
    if (!container) return;
    for (let i = 0; i < count; i++) {
        const p = document.createElement("div");
        const size = 20 + Math.random() * 60;
        p.className = "particle";
        p.style.cssText = `
            width: ${size}px;
            height: ${size}px;
            left: ${Math.random() * 100}%;
            animation-duration: ${8 + Math.random() * 12}s;
            animation-delay: ${Math.random() * 8}s;
            opacity: ${0.05 + Math.random() * 0.1};
        `;
        container.appendChild(p);
    }
}

// ── OTP Box Helper ─────────────────────────────────────────────────────────────
function initOTPBoxes(containerId, hiddenInputId, length = 6) {
    const container = document.getElementById(containerId);
    const hidden    = document.getElementById(hiddenInputId);
    if (!container || !hidden) return;

    container.innerHTML = "";
    const boxes = [];

    for (let i = 0; i < length; i++) {
        const box = document.createElement("input");
        box.type = "text";
        box.maxLength = 1;
        box.className = "otp-box";
        box.inputMode = "numeric";
        box.pattern = "[0-9]";

        box.addEventListener("input", () => {
            box.value = box.value.replace(/\D/g, "");
            if (box.value) {
                box.classList.add("filled");
                if (i < length - 1) boxes[i + 1].focus();
            } else {
                box.classList.remove("filled");
            }
            hidden.value = boxes.map(b => b.value).join("");
        });

        box.addEventListener("keydown", e => {
            if (e.key === "Backspace" && !box.value && i > 0) {
                boxes[i - 1].value = "";
                boxes[i - 1].classList.remove("filled");
                boxes[i - 1].focus();
                hidden.value = boxes.map(b => b.value).join("");
            }
        });

        box.addEventListener("paste", e => {
            e.preventDefault();
            const text = (e.clipboardData || window.clipboardData).getData("text").replace(/\D/g, "");
            [...text].slice(0, length).forEach((ch, idx) => {
                if (boxes[idx]) {
                    boxes[idx].value = ch;
                    boxes[idx].classList.add("filled");
                }
            });
            hidden.value = boxes.map(b => b.value).join("");
            const nextEmpty = boxes.find(b => !b.value);
            if (nextEmpty) nextEmpty.focus();
            else boxes[length - 1].focus();
        });

        boxes.push(box);
        container.appendChild(box);
    }
}

// ── Entry Page: Live Availability Strip ────────────────────────────────────────
async function initEntryLiveStrip() {
    const strip = document.getElementById("entryLiveStrip");
    if (!strip) return;
    try {
        const res  = await fetch("http://localhost:3000/api/slots");
        if (!res.ok) return;
        const data = await res.json();
        const avail = data.available ?? "—";
        const total = data.total    ?? "—";
        const rate  = data.ratePerHour ?? "—";
        strip.innerHTML = `
            <div class="entry-live-strip-item">
                <strong style="color:#22c55e">${avail}</strong>
                <span>Available Bays</span>
            </div>
            <div class="entry-live-strip-item">
                <strong>${total}</strong>
                <span>Total Slots</span>
            </div>
            <div class="entry-live-strip-item">
                <strong>₹${rate}</strong>
                <span>Per Hour</span>
            </div>
            <div class="live-badge">
                <span class="live-dot"></span> Live
            </div>
        `;
    } catch { /* server offline */ }
}

// ── Auto-enhance counter elements when value changes ──────────────────────────
const _origRenderSlots = window.renderSlots;
// Patch counter updates to animate
function patchCounterAnimation() {
    const toWatch = ["availableCount", "occupiedCount", "totalCount"];
    const observer = new MutationObserver(mutations => {
        mutations.forEach(m => {
            const el = m.target;
            const val = parseInt(el.textContent);
            if (!isNaN(val)) animateCounter(el, val, 600);
        });
    });
    toWatch.forEach(id => {
        const el = document.getElementById(id);
        if (el) observer.observe(el, { childList: true, characterData: true, subtree: true });
    });
}

// ── Init on DOM ready ──────────────────────────────────────────────────────────
document.addEventListener("DOMContentLoaded", () => {
    // Start live clock if element exists
    startLiveClock("liveClockDisplay");

    // Vehicle type card picker on entry page
    initVehicleTypePicker();

    // Entry page live strip
    initEntryLiveStrip();

    // Animated counters
    patchCounterAnimation();

    // Particles on login/register pages
    initParticles("loginParticles");

    // OTP boxes in forgot password modal
    initOTPBoxes("fpOtpBoxes", "fpOtpInput");

    // Launch confetti on receipt success page if status is Exited
    const statusBadge = document.querySelector(".user-badge");
    if (statusBadge && statusBadge.textContent.includes("Exited")) {
        setTimeout(() => launchConfetti(60), 500);
    }

    // Smooth hover on feature cards
    document.querySelectorAll("article.card").forEach(card => {
        card.style.cursor = "pointer";
    });
});

// Make launchConfetti globally available for confirmExit success
window.launchConfetti = launchConfetti;
