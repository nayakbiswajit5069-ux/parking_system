/* ==========================================================================
   ParkEase / CTC Parking — Frontend App Logic
   Uses fetch() to talk to backend at http://localhost:3000
   ========================================================================== */

let TOTAL_SLOTS = 12;
let RATE_PER_HOUR = 0; // will be set from backend
let dynamicSlots = [];
const API_BASE = "http://localhost:3000/api";

let activeSlotFilter = "all";

// --------------------------------------------------------------------------
// Theme & Screen Color Management (Light & Dark Mode)
// Kept in localStorage — theme is purely a UI preference, not server data
// --------------------------------------------------------------------------

function getStoredTheme() {
    return localStorage.getItem("parkingTheme") || "light";
}

function applyScreenTheme(theme) {
    if (theme === "dark") {
        document.documentElement.setAttribute("data-theme", "dark");
    } else {
        document.documentElement.removeAttribute("data-theme");
    }
    localStorage.setItem("parkingTheme", theme);
    syncThemeUI(theme);
}

function setScreenColor(theme) {
    applyScreenTheme(theme);
}

function toggleTheme() {
    const current = getStoredTheme();
    const next = current === "dark" ? "light" : "dark";
    applyScreenTheme(next);
}

function syncThemeUI(theme) {
    const lightBtn = document.getElementById("themeLightBtn");
    const darkBtn = document.getElementById("themeDarkBtn");
    if (lightBtn && darkBtn) {
        lightBtn.classList.toggle("active", theme === "light");
        darkBtn.classList.toggle("active", theme === "dark");
    }
    const guestIcon = document.getElementById("guestThemeIcon");
    const guestText = document.getElementById("guestThemeText");
    if (guestIcon) guestIcon.textContent = theme === "dark" ? "☀️" : "🌙";
    if (guestText) guestText.textContent = theme === "dark" ? "Light" : "Dark";
}

// Immediate theme apply on page load
(function initThemeImmediately() {
    const saved = localStorage.getItem("parkingTheme") || "light";
    if (saved === "dark") document.documentElement.setAttribute("data-theme", "dark");
})();

// --------------------------------------------------------------------------
// Session Management
// After login, the user object {name, email} is stored in sessionStorage.
// sessionStorage is per-tab and clears when the browser tab is closed.
// --------------------------------------------------------------------------

function getCurrentUser() {
    try {
        return JSON.parse(sessionStorage.getItem("parkingCurrentUser")) || null;
    } catch {
        return null;
    }
}

function setCurrentUser(user) {
    sessionStorage.setItem("parkingCurrentUser", JSON.stringify(user));
}

function clearCurrentUser() {
    sessionStorage.removeItem("parkingCurrentUser");
}

// For receipt: keep last receipt id in sessionStorage
function getReceiptId() {
    return sessionStorage.getItem("parkingReceiptId") || null;
}

function setReceiptId(id) {
    sessionStorage.setItem("parkingReceiptId", id);
}

// --------------------------------------------------------------------------
// UI Helpers
// --------------------------------------------------------------------------

function showMessage(text, isError = false) {
    const box = document.getElementById("message");
    if (!box) return;
    box.textContent = text;
    box.className = isError ? "message error" : "message";
    box.style.display = "block";
    box.scrollIntoView({ behavior: "smooth", block: "nearest" });
}

function escapeHTML(value) {
    return String(value ?? "").replace(/[&<>"']/g, char => ({
        "&": "&amp;",
        "<": "&lt;",
        ">": "&gt;",
        '"': "&quot;",
        "'": "&#39;"
    })[char]);
}

function money(amount) {
    return "₹" + Number(amount).toFixed(2);
}

function formatDate(value) {
    if (!value) return "N/A";
    return new Date(value).toLocaleString("en-IN", {
        dateStyle: "medium",
        timeStyle: "short"
    });
}

// Password toggle helper
function togglePassword(inputId, btn) {
    const input = document.getElementById(inputId);
    if (!input) return;
    if (input.type === "password") {
        input.type = "text";
        if (btn) btn.textContent = "🙈";
    } else {
        input.type = "password";
        if (btn) btn.textContent = "👁️";
    }
}

// --------------------------------------------------------------------------
// Profile Dropdown
// --------------------------------------------------------------------------

function toggleProfileDropdown(event) {
    if (event) event.stopPropagation();
    const wrapper = document.getElementById("profileDropdownWrapper");
    const menu = document.getElementById("profileDropdownMenu");
    if (!wrapper || !menu) return;
    const isOpen = menu.classList.contains("show");
    if (isOpen) {
        menu.classList.remove("show");
        wrapper.classList.remove("open");
    } else {
        menu.classList.add("show");
        wrapper.classList.add("open");
    }
}

window.addEventListener("click", (event) => {
    const wrapper = document.getElementById("profileDropdownWrapper");
    const menu = document.getElementById("profileDropdownMenu");
    if (wrapper && menu && menu.classList.contains("show")) {
        if (!wrapper.contains(event.target)) {
            menu.classList.remove("show");
            wrapper.classList.remove("open");
        }
    }
});

// --------------------------------------------------------------------------
// Connectivity Check
// --------------------------------------------------------------------------

async function checkServerConnection() {
    try {
        const res = await fetch(`${API_BASE}/slots`, { method: "GET" });
        return res.ok;
    } catch {
        return false;
    }
}

function showServerOfflineMessage() {
    const body = document.body;
    if (!body) return;
    // Only show once
    if (document.getElementById("serverOfflineBanner")) return;
    const banner = document.createElement("div");
    banner.id = "serverOfflineBanner";
    banner.style.cssText = `
        position: fixed; top: 0; left: 0; right: 0; z-index: 9999;
        background: #dc2626; color: #fff; text-align: center;
        padding: 12px 20px; font-size: 14px; font-weight: 600;
        box-shadow: 0 2px 8px rgba(0,0,0,0.3);
    `;
    banner.innerHTML = `
        ⚠️ Cannot connect to backend server. Please start it:
        <code style="background:rgba(255,255,255,0.2); padding:2px 8px; border-radius:4px; margin:0 6px;">
            run.bat
        </code>
        or <code style="background:rgba(255,255,255,0.2); padding:2px 8px; border-radius:4px; margin:0 6px;">
            server.exe
        </code>
        Then refresh this page.
    `;
    body.insertBefore(banner, body.firstChild);
}

/* ==========================================================================
   AUTH — Register & Login
   ========================================================================== */

async function registerUser(event) {
    event.preventDefault();

    const name = document.getElementById("name").value.trim();
    const email = document.getElementById("email").value.trim().toLowerCase();
    const phone = document.getElementById("phone").value.trim();
    const password = document.getElementById("password").value;

    if (!name || !email || !phone || !password) {
        return showMessage("Please fill in all required fields.", true);
    }
    if (password.length < 6) {
        return showMessage("Password must be at least 6 characters.", true);
    }

    showMessage("Creating your account...");

    try {
        const res = await fetch(`${API_BASE}/register`, {
            method: "POST",
            headers: { "Content-Type": "application/json" },
            body: JSON.stringify({ name, email, phone, password })
        });

        const data = await res.json();

        if (!res.ok) {
            return showMessage(data.error || "Registration failed. Please try again.", true);
        }

        showMessage("Account created successfully! Redirecting to login...");
        setTimeout(() => { window.location.href = "login.html"; }, 1000);

    } catch (err) {
        showServerOfflineMessage();
        showMessage("Cannot connect to server. Make sure the backend is running (server.exe or run.bat).", true);
    }
}

async function loginUser(event) {
    event.preventDefault();

    const email = document.getElementById("email").value.trim().toLowerCase();
    const password = document.getElementById("password").value;

    showMessage("Logging in...");

    try {
        const res = await fetch(`${API_BASE}/login`, {
            method: "POST",
            headers: { "Content-Type": "application/json" },
            body: JSON.stringify({ email, password })
        });

        const data = await res.json();

        if (!res.ok) {
            return showMessage(data.error || "Invalid email or password.", true);
        }

        // Save user in sessionStorage (per-tab, clears on close)
        setCurrentUser(data.user);

        showMessage("Login successful! Welcome back.");
        setTimeout(() => { window.location.href = "index.html"; }, 600);

    } catch (err) {
        showServerOfflineMessage();
        showMessage("Cannot connect to server. Make sure the backend is running (server.exe or run.bat).", true);
    }
}

function logoutUser() {
    clearCurrentUser();
    sessionStorage.removeItem("parkingReceiptId");
    window.location.href = "index.html";
}

/* ==========================================================================
   PARKING SLOTS — Render & Filter
   ========================================================================== */

function filterSlots(filterType) {
    activeSlotFilter = filterType;
    document.querySelectorAll(".filter-btn").forEach(btn => {
        btn.classList.toggle("active", btn.dataset.filter === filterType);
    });
    renderSlots();
}

async function renderSlots() {
    const grid = document.getElementById("slotGrid");
    if (!grid) return;

    // Show loading state
    grid.innerHTML = `<div style="grid-column:1/-1;text-align:center;padding:40px;color:var(--text-muted);">Loading slots...</div>`;

    let parkedVehicles = [];
    let available = TOTAL_SLOTS;
    let occupied = 0;

    try {
        const res = await fetch(`${API_BASE}/slots`);
        if (res.ok) {
            const data = await res.json();
            parkedVehicles = data.parkedVehicles || [];
            if (data.slots && Array.isArray(data.slots) && data.slots.length > 0) {
                dynamicSlots = data.slots;
                TOTAL_SLOTS = dynamicSlots.length;
            } else if (data.total) {
                TOTAL_SLOTS = data.total;
            }
            available = data.available ?? (TOTAL_SLOTS - parkedVehicles.length);
            occupied = data.occupied ?? parkedVehicles.length;
            if (data.ratePerHour) {
                RATE_PER_HOUR = Number(data.ratePerHour);
            }
        } else {
            throw new Error("API error");
        }
    } catch {
        showServerOfflineMessage();
        grid.innerHTML = `<div style="grid-column:1/-1;text-align:center;padding:40px;color:#dc2626;">
            ⚠️ Cannot load slots — server offline.<br>
            <small>Start the backend by running <code>run.bat</code> or <code>server.exe</code>, then refresh.</small>
        </div>`;
        return;
    }

    // Build slot occupancy map
    const occupiedSlotMap = {};
    parkedVehicles.forEach(v => { occupiedSlotMap[v.slot] = v; });

    grid.innerHTML = "";
    let displayedCount = 0;

    const slotsToRender = (dynamicSlots && dynamicSlots.length > 0)
        ? dynamicSlots
        : Array.from({ length: TOTAL_SLOTS }, (_, i) => "P" + String(i + 1).padStart(2, "0"));

    for (let i = 0; i < slotsToRender.length; i++) {
        const slot = slotsToRender[i];
        const vehicle = occupiedSlotMap[slot];
        const isOccupied = Boolean(vehicle);

        if (activeSlotFilter === "available" && isOccupied) continue;
        if (activeSlotFilter === "occupied" && !isOccupied) continue;

        displayedCount++;

        const element = document.createElement("div");
        element.className = "slot " + (isOccupied ? "occupied" : "available");
        element.title = isOccupied
            ? `Occupied by ${vehicle.number} (${vehicle.type})`
            : `Slot ${slot} is Available. Click to park.`;

        element.onclick = () => {
            if (!isOccupied) {
                window.location.href = `entry.html?slot=${encodeURIComponent(slot)}`;
            } else {
                window.location.href = `exit.html?plate=${encodeURIComponent(vehicle.number)}`;
            }
        };

        element.innerHTML = `
            <span class="slot-icon">${isOccupied ? "🚗" : "🅿️"}</span>
            <strong>${escapeHTML(slot)}</strong>
            <span class="slot-status-pill">${isOccupied ? "Occupied" : "Available"}</span>
            ${isOccupied ? `<small style="display:block;margin-top:6px;font-size:11px;color:#ef4444;font-weight:700;">${escapeHTML(vehicle.number)}</small>` : ""}
        `;

        grid.appendChild(element);
    }

    if (displayedCount === 0) {
        grid.innerHTML = `<div style="grid-column:1/-1;text-align:center;padding:40px;color:var(--text-muted);">No slots found matching the selected filter.</div>`;
    }

    // Update stat counters
    const availableElement = document.getElementById("availableCount");
    const occupiedElement = document.getElementById("occupiedCount");
    const totalElement = document.getElementById("totalCount");
    if (availableElement) availableElement.textContent = available;
    if (occupiedElement) occupiedElement.textContent = occupied;
    if (totalElement) totalElement.textContent = TOTAL_SLOTS;

    // Dynamic hourly rate display updates
    const hourlyRateEl = document.getElementById("hourlyRateDisplay");
    if (hourlyRateEl) hourlyRateEl.textContent = `₹${RATE_PER_HOUR}`;

    const heroHourly = document.getElementById("heroHourlyRate");
    if (heroHourly) heroHourly.textContent = `₹${RATE_PER_HOUR}`;

    const highlightRate = document.getElementById("highlightRateText");
    if (highlightRate) highlightRate.textContent = `Flat ₹${RATE_PER_HOUR}/Hour`;

    const entryRate = document.getElementById("entryRateDisplay");
    if (entryRate) entryRate.textContent = `${RATE_PER_HOUR}`;

    // Hero stat update
    const heroAvailable = document.getElementById("heroAvailableSlots");
    if (heroAvailable) heroAvailable.textContent = available;
}

/* ==========================================================================
   VEHICLE ENTRY
   ========================================================================== */

async function enterVehicle(event) {
    event.preventDefault();

    const currentUser = getCurrentUser();
    if (!currentUser) {
        showMessage("Please log in before registering a vehicle.", true);
        setTimeout(() => { window.location.href = "login.html"; }, 1200);
        return;
    }

    const number = document.getElementById("vehicleNumber").value.trim().toUpperCase();
    const type = document.getElementById("vehicleType").value;

    if (!number || !type) {
        return showMessage("Please fill in both vehicle number and type.", true);
    }

    showMessage("Registering vehicle...");

    try {
        const res = await fetch(`${API_BASE}/vehicles/enter`, {
            method: "POST",
            headers: { "Content-Type": "application/json" },
            body: JSON.stringify({
                number,
                type,
                ownerName: currentUser.name,
                ownerEmail: currentUser.email
            })
        });

        const data = await res.json();

        if (!res.ok) {
            return showMessage(data.error || "Could not register vehicle.", true);
        }

        // Save the vehicle id for the receipt page
        setReceiptId(data.vehicle.id);

        showMessage(`Vehicle registered successfully! Assigned Slot: ${data.vehicle.slot}. Redirecting to receipt...`);

        const form = document.getElementById("entryForm");
        if (form) form.reset();

        setTimeout(() => { window.location.href = "receipt.html"; }, 1200);

    } catch (err) {
        showServerOfflineMessage();
        showMessage("Cannot connect to server. Make sure the backend is running (server.exe or run.bat).", true);
    }
}

// License plate live preview
function setupPlatePreview() {
    const input = document.getElementById("vehicleNumber");
    const preview = document.getElementById("platePreviewText");
    if (!input || !preview) return;
    input.addEventListener("input", () => {
        const val = input.value.trim().toUpperCase();
        preview.textContent = val || "OD 02 AB 1234";
    });
}

/* ==========================================================================
   VEHICLE EXIT
   ========================================================================== */

async function searchVehicle(event) {
    if (event) event.preventDefault();

    const input = document.getElementById("exitVehicleNumber");
    if (!input) return;

    const number = input.value.trim().toUpperCase();
    const result = document.getElementById("exitResult");

    if (!number) {
        return showMessage("Please enter a vehicle registration number.", true);
    }

    // Must be logged in
    const currentUser = getCurrentUser();
    if (!currentUser) {
        if (result) result.innerHTML = "";
        showMessage("You must be logged in to exit a vehicle. Redirecting to login...", true);
        setTimeout(() => { window.location.href = "login.html"; }, 1500);
        return;
    }

    showMessage("Searching...");

    try {
        const res = await fetch(
            `${API_BASE}/vehicles/search?plate=${encodeURIComponent(number)}&email=${encodeURIComponent(currentUser.email)}`
        );

        const data = await res.json();

        const msgBox = document.getElementById("message");

        // ACCESS DENIED — different owner
        if (res.status === 403) {
            if (result) result.innerHTML = `
                <div class="card" style="border-top: 4px solid var(--danger); margin-top: 20px; text-align: center; padding: 28px;">
                    <div style="font-size: 48px; margin-bottom: 12px;">🔒</div>
                    <h3 style="color: var(--danger); font-size:20px; margin-bottom: 10px;">Access Denied</h3>
                    <p style="color: var(--text-secondary); margin-bottom: 16px; font-size:14px;">
                        Vehicle <strong>${escapeHTML(number)}</strong> is registered to a <strong>different account</strong>.
                        Only its owner can exit this vehicle.
                    </p>
                    <div style="background: var(--danger-bg); border: 1px solid var(--danger-border); border-radius: var(--radius-md); padding: 12px 16px; font-size: 13px; color: #991b1b; margin-bottom: 18px; text-align:left;">
                        🛡️ Registered to: <strong>${escapeHTML(data.ownerName || "another user")}</strong><br>
                        Please ask the owner to log in and exit their own vehicle.
                    </div>
                    <a href="login.html" class="btn btn-secondary btn-sm">Switch Account</a>
                </div>
            `;
            if (msgBox) msgBox.style.display = "none";
            return;
        }

        if (!res.ok) {
            if (result) result.innerHTML = "";
            return showMessage(data.error || "Vehicle not found.", true);
        }

        // Vehicle found and verified — show exit card
        if (msgBox) msgBox.style.display = "none";

        const { vehicle, ratePerHour: exitRate } = data;
        const displayRate = exitRate || RATE_PER_HOUR;

        // Calculate actual elapsed time from entry to NOW on the client side
        // (minimum 1 hour, rounded up)
        const entryMs = new Date(vehicle.entryTime).getTime();
        const nowMs   = Date.now();
        const diffMs  = nowMs - entryMs;
        const actualHours = Math.max(1, Math.ceil(diffMs / 3600000));
        const actualFee   = actualHours * displayRate;

        if (result) {
            result.innerHTML = `
                <div class="card" style="border-top: 4px solid var(--primary-600); margin-top: 20px;">
                    <div style="display:flex; justify-content:space-between; align-items:center; margin-bottom:14px;">
                        <span class="user-badge" style="background:var(--success-bg); color:var(--success); border-color:var(--success-border);">
                            ✅ Owner Verified — Active Session
                        </span>
                        <span style="font-size:13px; color:var(--text-muted);">Slot <strong>${escapeHTML(vehicle.slot)}</strong></span>
                    </div>

                    <h3 style="font-size: 22px; color: var(--primary-900); margin-bottom: 12px;">
                        ${escapeHTML(vehicle.number)}
                    </h3>

                    <div class="receipt-row">
                        <span>Owner / Driver</span>
                        <strong>${escapeHTML(vehicle.owner || "Registered Driver")}</strong>
                    </div>
                    <div class="receipt-row">
                        <span>Registered Email</span>
                        <strong style="color: var(--primary-600);">${escapeHTML(vehicle.email || "—")}</strong>
                    </div>
                    <div class="receipt-row">
                        <span>Vehicle Type</span>
                        <strong>${escapeHTML(vehicle.type)}</strong>
                    </div>
                    <div class="receipt-row">
                        <span>Entry Time</span>
                        <strong>${escapeHTML(formatDate(vehicle.entryTime))}</strong>
                    </div>
                    <div class="receipt-row">
                        <span>Billable Duration</span>
                        <strong>${actualHours} hr${actualHours > 1 ? "s" : ""} (@ ₹${displayRate}/hr)</strong>
                    </div>

                    <div class="receipt-total" style="margin-top:16px;">
                        <span>Total Amount Payable</span>
                        <strong>${money(actualFee)}</strong>
                    </div>

                    <div style="margin-top: 22px; display: grid; gap: 10px;">
                        <button class="btn btn-lg" type="button" onclick="confirmExit('${escapeHTML(vehicle.id)}')">
                            💳 Pay &amp; Confirm Exit
                        </button>
                    </div>
                </div>
            `;
        }

    } catch (err) {
        showServerOfflineMessage();
        showMessage("Cannot connect to server. Make sure the backend is running (server.exe or run.bat).", true);
    }
}

function quickSelectVehicle(plateNumber) {
    const input = document.getElementById("exitVehicleNumber");
    if (input) {
        input.value = plateNumber;
        searchVehicle();
    }
}

async function renderParkedChips() {
    const container = document.getElementById("parkedVehiclesChips");
    if (!container) return;

    const currentUser = getCurrentUser();

    if (!currentUser) {
        container.innerHTML = `<span style="font-size: 13px; color: var(--text-muted);">Log in to see your parked vehicles.</span>`;
        return;
    }

    try {
        const res = await fetch(`${API_BASE}/vehicles/my?email=${encodeURIComponent(currentUser.email)}`);
        if (!res.ok) throw new Error("API error");
        const data = await res.json();
        const myParked = data.vehicles || [];

        if (myParked.length === 0) {
            // Also get total count for context message
            let othersCount = 0;
            try {
                const slotsRes = await fetch(`${API_BASE}/slots`);
                if (slotsRes.ok) {
                    const slotsData = await slotsRes.json();
                    othersCount = slotsData.occupied || 0;
                }
            } catch { /* ignore */ }

            container.innerHTML = `<span style="font-size: 13px; color: var(--text-muted);">
                ${othersCount > 0
                    ? `You have no parked vehicles. (${othersCount} vehicle${othersCount > 1 ? "s" : ""} parked by other accounts — not accessible to you.)`
                    : "You have no vehicles currently parked."}
            </span>`;
            return;
        }

        container.innerHTML = myParked.map(v => `
            <button type="button" class="quick-chip" onclick="quickSelectVehicle('${escapeHTML(v.number)}')">
                🚗 ${escapeHTML(v.number)} (${escapeHTML(v.slot)})
            </button>
        `).join("");

    } catch {
        container.innerHTML = `<span style="font-size: 13px; color: var(--text-muted);">Could not load your vehicles.</span>`;
    }
}

async function confirmExit(id) {
    const currentUser = getCurrentUser();
    if (!currentUser) {
        showMessage("Your session has expired. Please log in again.", true);
        setTimeout(() => { window.location.href = "login.html"; }, 1200);
        return;
    }

    showMessage("Processing checkout...");

    try {
        const res = await fetch(`${API_BASE}/vehicles/exit/${id}`, {
            method: "POST",
            headers: { "Content-Type": "application/json" },
            body: JSON.stringify({ email: currentUser.email })
        });

        const data = await res.json();

        if (!res.ok) {
            return showMessage(data.error || "Checkout failed. Please try again.", true);
        }

        // Save receipt id for receipt page
        setReceiptId(data.vehicle.id);

        showMessage("✅ Checkout successful! Generating your exit receipt...");
        if (typeof launchConfetti === "function") launchConfetti(80);
        setTimeout(() => { window.location.href = "receipt.html"; }, 1200);

    } catch (err) {
        showServerOfflineMessage();
        showMessage("Cannot connect to server. Make sure the backend is running (server.exe or run.bat).", true);
    }
}

/* ==========================================================================
   RECEIPT PAGE
   ========================================================================== */

async function renderReceipt() {
    const target = document.getElementById("receiptDetails");
    if (!target) return;

    const receiptId = getReceiptId();

    if (!receiptId) {
        target.innerHTML = `
            <div style="text-align: center; padding: 30px 10px; color: var(--text-muted);">
                <p style="font-size: 16px; margin-bottom: 15px;">No recent parking receipt available.</p>
                <a href="entry.html" class="btn btn-secondary">Check-In a Vehicle</a>
            </div>
        `;
        return;
    }

    target.innerHTML = `<div style="text-align:center;padding:30px;color:var(--text-muted);">Loading receipt...</div>`;

    try {
        const res = await fetch(`${API_BASE}/vehicles/receipt/${receiptId}`);

        if (!res.ok) {
            throw new Error("Not found");
        }

        const data = await res.json();
        const receipt = data.vehicle;

        const isExited = receipt.status === "Exited";
        const receiptRate = receipt.ratePerHour || RATE_PER_HOUR;
        let hours, fee;
        if (isExited) {
            hours = receipt.billableHours;
            fee = receipt.fee;
        } else {
            const ms = new Date() - new Date(receipt.entryTime);
            hours = Math.max(1, Math.ceil(ms / 3600000));
            fee = hours * receiptRate;
        }

        target.innerHTML = `
            <div class="receipt-row">
                <span>Ticket / Booking ID</span>
                <strong>#${escapeHTML(receipt.id)}</strong>
            </div>
            <div class="receipt-row">
                <span>Owner Name</span>
                <strong>${escapeHTML(receipt.owner || "Registered Customer")}</strong>
            </div>
            <div class="receipt-row">
                <span>Vehicle Number</span>
                <strong style="color: var(--primary-600); font-size: 16px;">${escapeHTML(receipt.number)}</strong>
            </div>
            <div class="receipt-row">
                <span>Vehicle Type</span>
                <strong>${escapeHTML(receipt.type)}</strong>
            </div>
            <div class="receipt-row">
                <span>Assigned Slot</span>
                <strong style="background: var(--primary-50); padding: 2px 10px; border-radius: 6px; border: 1px solid var(--primary-200); color: var(--primary-800);">
                    ${escapeHTML(receipt.slot)}
                </strong>
            </div>
            <div class="receipt-row">
                <span>Entry Timestamp</span>
                <strong>${escapeHTML(formatDate(receipt.entryTime))}</strong>
            </div>
            ${isExited ? `
            <div class="receipt-row">
                <span>Exit Timestamp</span>
                <strong>${escapeHTML(formatDate(receipt.exitTime))}</strong>
            </div>
            ` : ""}
            <div class="receipt-row">
                <span>Billable Duration</span>
                <strong>${hours} hr${hours > 1 ? "s" : ""} ${isExited ? "(Final)" : "(Estimated)"}</strong>
            </div>
            <div class="receipt-row">
                <span>Rate</span>
                <strong>₹${receiptRate}/hour</strong>
            </div>
            <div class="receipt-total">
                <span>${isExited ? "Total Paid Amount" : "Estimated Amount"}</span>
                <strong>${money(fee)}</strong>
            </div>
            <div style="text-align:center; margin-top: 18px;">
                <span class="user-badge" style="${isExited ? 'background: #eff6ff; color: #1e40af; border-color: #bfdbfe;' : 'background: #ecfdf5; color: #047857; border-color: #a7f3d0;'}">
                    ● Status: ${escapeHTML(receipt.status)}
                </span>
            </div>
        `;

    } catch {
        target.innerHTML = `
            <div style="text-align: center; padding: 30px 10px; color: var(--text-muted);">
                <p>Could not load receipt. The server may be offline.</p>
                <a href="entry.html" class="btn btn-secondary" style="margin-top:12px;">Check-In a Vehicle</a>
            </div>
        `;
    }
}

/* ==========================================================================
   NAVIGATION & PROFILE DROPDOWN
   ========================================================================== */

function updateNavigation() {
    const user = getCurrentUser();
    const navAuth = document.getElementById("navAuthSection");
    const currentTheme = getStoredTheme();

    if (navAuth) {
        if (user) {
            const initial = (user.name || "U").charAt(0).toUpperCase();
            navAuth.innerHTML = `
                <div class="profile-dropdown-wrapper" id="profileDropdownWrapper">
                    <button type="button" class="profile-trigger-btn" onclick="toggleProfileDropdown(event)" title="Click to open profile &amp; screen color settings">
                        <span class="profile-trigger-avatar">${initial}</span>
                        <span class="profile-trigger-name">${escapeHTML(user.name)}</span>
                        <span class="profile-chevron">▼</span>
                    </button>

                    <div class="profile-dropdown-menu" id="profileDropdownMenu">
                        <div class="dropdown-user-header">
                            <div class="dropdown-avatar-large">${initial}</div>
                            <div class="dropdown-user-details">
                                <strong>${escapeHTML(user.name)}</strong>
                                <span class="user-email-text">${escapeHTML(user.email || "")}</span>
                                <span class="driver-status-badge">● Active Driver</span>
                            </div>
                        </div>

                        <div class="dropdown-divider"></div>

                        <div class="dropdown-section">
                            <div class="dropdown-section-title">Screen Color</div>
                            <div class="theme-switcher-box">
                                <button type="button" class="theme-mode-btn ${currentTheme === 'light' ? 'active' : ''}" id="themeLightBtn" onclick="setScreenColor('light')">
                                    <span>☀️</span>
                                    <span>Light</span>
                                </button>
                                <button type="button" class="theme-mode-btn ${currentTheme === 'dark' ? 'active' : ''}" id="themeDarkBtn" onclick="setScreenColor('dark')">
                                    <span>🌙</span>
                                    <span>Dark</span>
                                </button>
                            </div>
                        </div>

                        <div class="dropdown-divider"></div>

                        <div class="dropdown-section">
                            <button type="button" class="dropdown-item-btn logout-item" onclick="logoutUser()">
                                <span style="font-size: 16px;">🚪</span>
                                <span>Log Out</span>
                            </button>
                        </div>
                    </div>
                </div>
            `;
        } else {
            navAuth.innerHTML = `
                <button type="button" class="guest-theme-btn" onclick="toggleTheme()" title="Toggle Screen Color (Light / Dark)">
                    <span id="guestThemeIcon">${currentTheme === 'dark' ? '☀️' : '🌙'}</span>
                    <span id="guestThemeText">${currentTheme === 'dark' ? 'Light' : 'Dark'}</span>
                </button>
                <a href="login.html" class="btn btn-sm btn-secondary">Login</a>
                <a href="register.html" class="btn btn-sm">Register</a>
            `;
        }
    }

    syncThemeUI(currentTheme);

    // Check URL params for pre-filling exit plate
    const urlParams = new URLSearchParams(window.location.search);
    const exitPlateParam = urlParams.get("plate");
    if (exitPlateParam) {
        const exitInput = document.getElementById("exitVehicleNumber");
        if (exitInput) {
            exitInput.value = exitPlateParam;
            searchVehicle();
        }
    }
}

/* ==========================================================================
   EXIT PAGE — Auth Gate
   ========================================================================== */

function initExitPage() {
    const authGate = document.getElementById("exitAuthGate");
    const formCard = document.getElementById("exitFormCard");
    if (!authGate || !formCard) return;

    const user = getCurrentUser();
    if (!user) {
        authGate.style.display = "block";
        formCard.style.display = "none";
    } else {
        authGate.style.display = "none";
        formCard.style.display = "block";
    }
}

/* ==========================================================================
   INITIALIZATION
   ========================================================================== */

// Fetch latest rate from backend and update all rate displays on page
async function fetchAndApplyRate() {
    try {
        const res = await fetch(`${API_BASE}/slots`);
        if (res.ok) {
            const data = await res.json();
            if (data.ratePerHour) {
                RATE_PER_HOUR = Number(data.ratePerHour);
            }
        }
    } catch { /* server offline — keep default */ }

    // Update every rate element on the page
    const els = [
        document.getElementById("hourlyRateDisplay"),
        document.getElementById("heroHourlyRate"),
        document.getElementById("entryRateDisplay"),
    ];
    els.forEach(el => { if (el) el.textContent = `${RATE_PER_HOUR}`; });

    const hl = document.getElementById("highlightRateText");
    if (hl) hl.textContent = `Flat ₹${RATE_PER_HOUR}/Hour`;
}

document.addEventListener("DOMContentLoaded", async () => {
    updateNavigation();
    initExitPage();
    await fetchAndApplyRate();   // always load fresh rate first
    renderSlots();
    renderReceipt();
    setupPlatePreview();
    renderParkedChips();
});
