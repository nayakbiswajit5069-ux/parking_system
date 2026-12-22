const fs = require('fs');
let c = fs.readFileSync('Frontend/html/exit.html', 'utf8');

const newSection = `    <div class="container-narrow" style="margin: 0 auto;">

        <!-- Auth Gate: shown when user is not logged in (controlled by JS in updateNavigation) -->
        <div id="exitAuthGate" style="display:none; text-align:center; padding:36px 28px; background:var(--bg-surface); border:1px solid var(--border-color); border-radius:var(--radius-lg); box-shadow:var(--shadow-md); margin-bottom:24px;">
            <div style="font-size:52px; margin-bottom:14px;">&#x1F510;</div>
            <h3 style="color:var(--primary-900); font-size:20px; margin-bottom:10px;">Login Required</h3>
            <p style="color:var(--text-secondary); margin-bottom:22px; font-size:14.5px;">
                You must be logged in to exit a vehicle.<br>
                Only the <strong>registered owner</strong> can checkout their own vehicle.
            </p>
            <div style="display:flex; gap:12px; justify-content:center; flex-wrap:wrap;">
                <a href="login.html" class="btn">Login to Continue</a>
                <a href="register.html" class="btn btn-secondary">Create Account</a>
            </div>
        </div>

        <section class="card" style="padding: 34px;" id="exitFormCard">
            <div id="message" class="message"></div>

            <form onsubmit="searchVehicle(event)">
                <div class="form-group">
                    <label for="exitVehicleNumber">Vehicle Registration Number</label>
                    <div class="input-wrap">
                        <span class="input-icon">&#x1F50D;</span>
                        <input type="text" id="exitVehicleNumber" class="input-with-icon"
                               required maxlength="20"
                               placeholder="e.g. OD02AB1234"
                               style="text-transform:uppercase; font-weight:700; letter-spacing:1px;">
                    </div>
                </div>

                <!-- Quick chips: only shows current user's own parked vehicles (filtered by JS) -->
                <div style="margin: 16px 0 22px;">
                    <span style="font-size: 12.5px; font-weight: 700; color: var(--text-muted); text-transform: uppercase;">
                        Your Parked Vehicles (Click to Quick-Select):
                    </span>
                    <div id="parkedVehiclesChips" class="parked-quick-chips">
                        <span style="font-size: 13px; color: var(--text-muted);">Loading...</span>
                    </div>
                </div>

                <button type="submit" class="btn btn-lg" style="width: 100%;">
                    Search &amp; Calculate Fee &rarr;
                </button>
            </form>
        </section>

        <!-- Calculation & Checkout Result -->
        <section id="exitResult"></section>
    </div>
</main>`;

const startMark = '    <div class="container-narrow" style="margin: 0 auto;">';
const endMark = '\n</main>';

const startIdx = c.indexOf(startMark);
const endIdx = c.indexOf(endMark, startIdx);

if (startIdx === -1 || endIdx === -1) {
    console.error('Markers not found. startIdx:', startIdx, 'endIdx:', endIdx);
    process.exit(1);
}

const before = c.slice(0, startIdx);
const after = c.slice(endIdx + endMark.length);
const result = before + newSection + after;

fs.writeFileSync('Frontend/html/exit.html', result, 'utf8');
console.log('exit.html patched. Length:', result.length);

