// web/portal/ota.js
// OTA sub-pill — "OTA" under the System tab.
// 4-card layout: Firmware (status) | Settings (channel + auto-check) |
//                Updates (GitHub check + progress) | Advanced (upload + rollback)

(function() {
  const container = document.getElementById('tab-ota');

  // -------------------------------------------------------------------------
  // Render the initial HTML scaffold
  // -------------------------------------------------------------------------
  container.innerHTML = `
    <!-- Card 1: Firmware — read-only status -->
    <article>
      <header>Firmware</header>
      <div id="ota-firmware-info">
        <p style="color: var(--text-muted);">Loading...</p>
      </div>
    </article>

      <!-- Card 2: Settings — channel + auto-check + check hour -->
    <article>
      <header>Settings</header>

      <div style="display:flex; justify-content:space-between; align-items:center; padding:0.6rem 0; border-bottom:1px solid var(--border);">
        <div>
          <span style="font-size:0.85rem; font-weight:600;">Enable Firmware Updates</span>
          <span style="display:block; font-size:0.75rem; color:var(--text-muted); margin-top:2px;">Master switch — allow firmware to be applied to this device</span>
        </div>
        <label class="toggle-switch" style="position:relative; width:44px; height:24px; flex-shrink:0;">
          <input type="checkbox" id="ota-updates-enabled" style="opacity:0; width:0; height:0;">
          <span style="position:absolute; cursor:pointer; top:0; left:0; right:0; bottom:0;
                       background:var(--border); border-radius:24px; transition:0.3s;">
            <span style="position:absolute; height:18px; width:18px; left:3px; bottom:3px;
                         background:white; border-radius:50%; transition:0.3s; box-shadow:0 1px 3px rgba(0,0,0,0.3);"></span>
          </span>
        </label>
      </div>

      <div style="display:flex; justify-content:space-between; align-items:center; padding:0.6rem 0; border-bottom:1px solid var(--border);">
        <div>
          <span style="font-size:0.85rem; font-weight:600;">Auto-Check for Updates</span>
          <span style="display:block; font-size:0.75rem; color:var(--text-muted); margin-top:2px;">Periodically poll GitHub for new releases</span>
        </div>
        <label class="toggle-switch" style="position:relative; width:44px; height:24px; flex-shrink:0;">
          <input type="checkbox" id="ota-autocheck" style="opacity:0; width:0; height:0;">
          <span style="position:absolute; cursor:pointer; top:0; left:0; right:0; bottom:0;
                       background:var(--border); border-radius:24px; transition:0.3s;">
            <span style="position:absolute; height:18px; width:18px; left:3px; bottom:3px;
                         background:white; border-radius:50%; transition:0.3s; box-shadow:0 1px 3px rgba(0,0,0,0.3);"></span>
          </span>
        </label>
      </div>

      <div style="display:flex; justify-content:space-between; align-items:center; padding:0.6rem 0; border-bottom:1px solid var(--border);">
        <div>
          <span style="font-size:0.85rem; font-weight:600;">Check on Boot</span>
          <span style="display:block; font-size:0.75rem; color:var(--text-muted); margin-top:2px;">Run a check immediately when Wi-Fi connects</span>
        </div>
        <label class="toggle-switch" style="position:relative; width:44px; height:24px; flex-shrink:0;">
          <input type="checkbox" id="ota-check-on-boot" style="opacity:0; width:0; height:0;">
          <span style="position:absolute; cursor:pointer; top:0; left:0; right:0; bottom:0;
                       background:var(--border); border-radius:24px; transition:0.3s;">
            <span style="position:absolute; height:18px; width:18px; left:3px; bottom:3px;
                         background:white; border-radius:50%; transition:0.3s; box-shadow:0 1px 3px rgba(0,0,0,0.3);"></span>
          </span>
        </label>
      </div>

      <div style="display:flex; justify-content:space-between; align-items:center; padding:0.6rem 0; border-bottom:1px solid var(--border);">
        <div>
          <span style="font-size:0.85rem; font-weight:600;">Daily Check Time</span>
          <span style="display:block; font-size:0.75rem; color:var(--text-muted); margin-top:2px;">Hour of day for automatic update check</span>
        </div>
        <select id="ota-check-hour" style="width:auto; min-width:90px; margin-bottom:0;">
          ${Array.from({length:24}, (_,i) => `<option value="${i}">${String(i).padStart(2,'0')}:00</option>`).join('')}
        </select>
      </div>

      <div style="padding:0.6rem 0 0;">
        <label style="font-size:0.85rem; font-weight:600; display:block; margin-bottom:0.4rem;">Update Channel</label>
        <select id="ota-channel" style="width:100%; margin-bottom:0;">
          <option value="stable">Stable</option>
          <option value="beta">Beta</option>
          <option value="rc">RC</option>
          <option value="dev">Dev</option>
        </select>
      </div>
    </article>

    <!-- Card 3: Updates — GitHub check + progress bar -->
    <article>
      <header>Updates</header>
      <!-- Low-memory advisory — shown when free DRAM < OTA stack threshold -->
      <div id="ota-low-memory-warning"
        style="display:none; background:rgba(249,168,37,0.12); border:1px solid var(--warning);
               border-radius:8px; padding:0.6rem 0.8rem; margin-bottom:0.8rem; font-size:0.82rem;
               color:var(--warning); line-height:1.4;">
        ⚠️ <strong>Low memory</strong> — OTA task may fail to start.<br>
        <span id="ota-low-memory-detail"></span>
      </div>
      <button id="btn-ota-check" style="width:100%;">Check for Updates</button>
      <div id="ota-check-status" style="margin-top:0.5rem; font-size:0.85rem; text-align:center;"></div>

      <div id="ota-available-panel" style="display:none; margin-top:0.8rem; padding:0.75rem; background:var(--bg); border:1px solid var(--border); border-radius:8px;">
        <div id="ota-available-details"></div>
        <button id="btn-ota-install" style="width:100%; margin-top:0.7rem;">Confirm Install</button>
      </div>

      <div id="ota-progress-wrapper" style="display:none; margin-top:1rem;">
        <div style="display:flex; justify-content:space-between; font-size:0.8rem; margin-bottom:4px;">
          <span id="ota-progress-label">Idle</span>
          <span id="ota-progress-pct"></span>
        </div>
        <div style="background:var(--bg); border-radius:6px; height:10px; overflow:hidden; border:1px solid var(--border);">
          <div id="ota-progress-bar" style="width:0%; height:100%; background:var(--primary); border-radius:6px; transition:width 0.3s ease;"></div>
        </div>
      </div>
    </article>

    <!-- Card 4: Advanced — manual upload + rollback -->
    <article class="advanced-drawer">
      <details>
        <summary class="advanced-summary">Advanced</summary>

      <p style="font-size:0.85rem; color:var(--text-muted); margin-bottom:0.8rem;">
        Upload a signed firmware binary directly. Both the compiled <code>.bin</code>
        and its matching <code>.sig</code> signature file are required.
      </p>

      <input type="file" id="ota-file-bin" accept=".bin" style="display:none;" />
      <input type="file" id="ota-file-sig" accept=".sig" style="display:none;" />

      <div style="display:flex; flex-direction:column; gap:0.5rem; margin-bottom:0.8rem;">
        <div style="display:flex; gap:8px; align-items:center;">
          <label for="ota-file-bin"
            style="display:inline-block; padding:0.4rem 0.8rem; background:var(--card-bg); color:var(--text);
                   border:1px solid var(--border); border-radius:10px; font-size:0.8rem;
                   cursor:pointer; white-space:nowrap; min-width:100px; text-align:center;">
            Firmware (.bin)
          </label>
          <span id="ota-file-bin-name" style="font-size:0.8rem; color:var(--text-muted); overflow:hidden; text-overflow:ellipsis; white-space:nowrap;">
            No file selected
          </span>
        </div>
        <div style="display:flex; gap:8px; align-items:center;">
          <label for="ota-file-sig"
            style="display:inline-block; padding:0.4rem 0.8rem; background:var(--card-bg); color:var(--text);
                   border:1px solid var(--border); border-radius:10px; font-size:0.8rem;
                   cursor:pointer; white-space:nowrap; min-width:100px; text-align:center;">
            Signature (.sig)
          </label>
          <span id="ota-file-sig-name" style="font-size:0.8rem; color:var(--text-muted); overflow:hidden; text-overflow:ellipsis; white-space:nowrap;">
            No file selected
          </span>
        </div>
      </div>

      <button id="btn-ota-upload" disabled
        style="width:100%; background:var(--card-bg); color:var(--text-muted);
               border:1px solid var(--border); margin-bottom:0.8rem; cursor:not-allowed;">
        Upload Firmware
      </button>
      <div id="ota-upload-progress-wrapper" style="display:none; margin-bottom:0.8rem;">
        <div style="display:flex; justify-content:space-between; align-items:baseline; margin-bottom:4px;">
          <span id="ota-upload-progress-label" style="font-size:0.75rem; color:var(--text-muted);">Uploading...</span>
          <span id="ota-upload-progress-pct" style="font-size:0.75rem; font-weight:600; color:var(--primary);">0%</span>
        </div>
        <div style="background:var(--bg); border-radius:6px; height:10px; overflow:hidden; border:1px solid var(--border);">
          <div id="ota-upload-progress-bar" style="width:0%; height:100%; background:var(--primary); border-radius:6px; transition:width 0.3s ease;"></div>
        </div>
      </div>
      <div id="ota-upload-status" style="font-size:0.8rem; text-align:center; margin-bottom:0.8rem;"></div>

      <div style="border-top:1px solid var(--warning); padding-top:0.8rem;">
        <button id="btn-ota-rollback" style="width:100%; background:var(--card-bg); color:var(--warning); border:1px solid var(--warning);">
          Rollback to Previous
        </button>
      </div>
        </details>
    </article>
  `;

  // -------------------------------------------------------------------------
  // Helper: set toggle visual state
  // -------------------------------------------------------------------------
  function setToggleState(checkbox, checked) {
    checkbox.checked = checked;
    const slider = checkbox.nextElementSibling;
    if (!slider) return;
    const dot = slider.querySelector('span');
    slider.style.background = checked ? 'var(--primary)' : 'var(--border)';
    if (dot) dot.style.left = checked ? '22px' : '3px';
  }

  // -------------------------------------------------------------------------
  // Helper: render a key/value info row
  // -------------------------------------------------------------------------
  function infoRow(label, value, borderBottom) {
    const border = borderBottom !== false ? 'border-bottom:1px solid var(--border);' : '';
    return `<div style="display:flex; justify-content:space-between; padding:0.4rem 0; ${border} font-size:0.85rem;">
      <span style="color:var(--text-muted);">${label}</span>
      <strong>${value}</strong>
    </div>`;
  }

  // -------------------------------------------------------------------------
  // Helper: HTML-escape untrusted strings before inserting into innerHTML
  // -------------------------------------------------------------------------
  function esc(str) {
    if (typeof window.escapeHtml === 'function') {
      return window.escapeHtml(str == null ? '' : String(str));
    }
    return String(str == null ? '' : str)
      .replace(/&/g, '&amp;')
      .replace(/</g, '&lt;')
      .replace(/>/g, '&gt;')
      .replace(/"/g, '&quot;')
      .replace(/'/g, '&#39;');
  }

  // -------------------------------------------------------------------------
  // Helper: Format firmware version with release notes hyperlink (when configured)
  // -------------------------------------------------------------------------
  function formatVersionLink(ver, baseUrl, isPreExpanded) {
    if (!ver || ver === '?' || ver === 'unknown') {
      return ver === 'unknown' ? 'unknown' : 'v' + esc(ver || '?');
    }
    const tag = (ver.startsWith('v') || ver.startsWith('V')) ? ver : 'v' + ver;
    if (!baseUrl) {
      return esc(tag);
    }
    let url;
    if (baseUrl.includes('{version}')) {
      url = baseUrl.replace('{version}', encodeURIComponent(tag));
    } else if (isPreExpanded || baseUrl.endsWith('/' + tag) || baseUrl.endsWith('/' + ver)) {
      url = baseUrl;
    } else {
      url = baseUrl.replace(/\/+$/, '') + '/' + encodeURIComponent(tag);
    }
    if (!/^(https?:\/\/|\/)/i.test(url)) {
      return esc(tag);
    }
    return `<a href="${esc(url)}" target="_blank" rel="noopener noreferrer" style="color:var(--primary); text-decoration:underline;">${esc(tag)}</a>`;
  }

  // -------------------------------------------------------------------------
  // Helper: Format byte count as KB / MB
  // -------------------------------------------------------------------------
  function formatBytes(bytes) {
    const num = Number(bytes);
    if (!num || num <= 0) return '';
    if (num >= 1024 * 1024) {
      return (num / (1024 * 1024)).toFixed(2) + ' MB';
    }
    return Math.round(num / 1024) + ' KB';
  }

  // -------------------------------------------------------------------------
  // Helper: Render or hide #ota-available-panel
  // -------------------------------------------------------------------------
  function renderAvailablePanel(data) {
    const panel = document.getElementById('ota-available-panel');
    const detailsEl = document.getElementById('ota-available-details');
    const installBtn = document.getElementById('btn-ota-install');
    if (!panel || !detailsEl) return;

    if (!data || data.update_available !== true) {
      panel.style.display = 'none';
      detailsEl.innerHTML = '';
      if (installBtn) {
        installBtn.disabled = false;
        installBtn.textContent = 'Confirm Install';
      }
      return;
    }

    const availVer = data.available_version || '';
    const availCh = data.available_channel || data.channel || '';
    const secVer = (data.available_security_version !== undefined)
      ? data.available_security_version
      : data.security_version;
    const sizeBytes = (data.available_size !== undefined)
      ? data.available_size
      : data.size;
    const hasExpandedUrl = !!data.available_release_notes_url;
    const notesUrl = data.available_release_notes_url || data.release_notes_url || '';

    const hasSecVer = (secVer !== undefined && secVer !== null);
    const hasSize = (Number(sizeBytes) > 0);

    let rows = '';
    rows += infoRow('Available Version', formatVersionLink(availVer, notesUrl, hasExpandedUrl), !!(availCh || hasSecVer || hasSize));
    if (availCh) {
      rows += infoRow('Channel', esc(availCh), !!(hasSecVer || hasSize));
    }
    if (hasSecVer) {
      rows += infoRow('Security Version', esc(String(secVer)), hasSize);
    }
    if (hasSize) {
      rows += infoRow('Size', esc(formatBytes(sizeBytes)), false);
    }
    detailsEl.innerHTML = rows;
    if (installBtn) {
      installBtn.disabled = false;
      installBtn.textContent = 'Confirm Install';
    }
    panel.style.display = 'block';
  }

  // -------------------------------------------------------------------------
  // Load and render: Card 1 (Firmware) + Card 2 initial state (Settings)
  // Single merged call: /api/system + /api/ota status
  // -------------------------------------------------------------------------
  async function loadStatus() {
    const infoEl = document.getElementById('ota-firmware-info');

    try {
      // Both calls in parallel
      const [sys, ota] = await Promise.all([
        window.apiFetch('/api/system'),
        window.apiFetch('/api/ota', {
          method: 'POST',
          headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify({ action: 'status' })
        })
      ]);

      // --- Card 1: Firmware ---
      let rows = '';
      rows += infoRow('Version',   formatVersionLink(ota.version || sys.firmware_version, ota.release_notes_url || ota.releaseNotesUrl || sys.release_notes_url));
      rows += infoRow('Partition', esc(sys.ota_running_partition || sys.partition || '?'));
      rows += infoRow('Board',     esc(ota.boardId   || '?'));
      if (ota.otaMaintenanceMode === true) {
        const intentText = ota.otaBootIntent ? ' (' + esc(ota.otaBootIntent) + ')' : '';
        rows += infoRow('Mode', '<span style="color:var(--warning);">OTA Maintenance' + intentText + '</span>', !!ota.lastError);
      }
      if (ota.lastError) {
        rows += infoRow('Last Error',
          '<span style="color:var(--error);">' + esc(ota.lastError) + '</span>', false);
      }
      infoEl.innerHTML = rows;

      // Card 2: Settings — restore saved state
      if (ota.channel) {
        document.getElementById('ota-channel').value = ota.channel;
      }
      const updatesEnabledCb = document.getElementById('ota-updates-enabled');
      if (updatesEnabledCb && ota.hasOwnProperty('updatesEnabled')) {
        setToggleState(updatesEnabledCb, !!ota.updatesEnabled);
      }
      const autoCheckCb = document.getElementById('ota-autocheck');
      if (autoCheckCb && ota.hasOwnProperty('autoCheck')) {
        setToggleState(autoCheckCb, !!ota.autoCheck);
      }
      const checkOnBootCb = document.getElementById('ota-check-on-boot');
      if (checkOnBootCb && ota.hasOwnProperty('checkOnBoot')) {
        setToggleState(checkOnBootCb, !!ota.checkOnBoot);
      }
      if (ota.hasOwnProperty('checkHour')) {
        document.getElementById('ota-check-hour').value = ota.checkHour;
      }

      // --- Card 3: Low-memory advisory ---
      const warningEl = document.getElementById('ota-low-memory-warning');
      const detailEl  = document.getElementById('ota-low-memory-detail');
      const maxAlloc = (sys.heap_max_alloc !== undefined)
        ? sys.heap_max_alloc
        : (ota.dram_max_alloc_bytes !== undefined ? ota.dram_max_alloc_bytes : ota.dram_free_bytes);
      if (warningEl && detailEl && maxAlloc !== undefined && ota.ota_stack_bytes !== undefined) {
        const required = ota.ota_stack_bytes;
        if (maxAlloc < required) {
          const freeKB     = Math.round(maxAlloc / 1024);
          const requiredKB = Math.round(required / 1024);
          detailEl.textContent =
            `Largest free DRAM block: ${freeKB} KB — Required: ${requiredKB} KB.` +
            ` Free memory or reboot before starting an OTA update.`;
          warningEl.style.display = 'block';
        } else {
          warningEl.style.display = 'none';
        }
      }

      // --- Card 3: Available update panel (e.g. triggered via MCP ota_check_now) ---
      renderAvailablePanel(ota.update_available === true ? ota : null);

    } catch (error) {
      infoEl.innerHTML = '<p style="color:var(--error);">Error loading firmware info.</p>';
    }
  }

  // -------------------------------------------------------------------------
  // Card 3: Check for Updates (non-flashing check -> confirm -> install)
  // -------------------------------------------------------------------------
  let statusPollInterval = null;
  let checkInFlight = false; // true while an install/download task is running
  let rebootingForOta = false;
  let transientPollErrors = 0;

  document.getElementById('btn-ota-check').addEventListener('click', async () => {
    const statusEl = document.getElementById('ota-check-status');
    const btn = document.getElementById('btn-ota-check');

    btn.disabled = true;
    btn.textContent = 'Checking...';
    statusEl.style.color = 'var(--primary)';
    statusEl.textContent = 'Checking for updates...';
    document.getElementById('ota-progress-wrapper').style.display = 'none';
    renderAvailablePanel(null);

    try {
      const response = await window.apiFetch('/api/ota/check', {
        method: 'POST'
      });

      if (response && response.update_available === true) {
        statusEl.style.color = 'var(--primary)';
        statusEl.textContent = 'Update available';
        renderAvailablePanel(response);
      } else {
        renderAvailablePanel(null);
        document.getElementById('ota-progress-wrapper').style.display = 'none';
        statusEl.style.color = 'var(--success)';
        statusEl.textContent = '✓ Already up to date';
      }
    } catch (error) {
      renderAvailablePanel(null);
      statusEl.style.color = 'var(--error)';
      const errMsg = (error && error.body && (error.body.error || error.body.msg))
        ? String(error.body.error || error.body.msg)
        : 'Failed to check for updates.';
      statusEl.textContent = errMsg;
    } finally {
      btn.disabled = false;
      btn.textContent = 'Check for Updates';
    }
  });

  document.getElementById('btn-ota-install').addEventListener('click', async () => {
    const statusEl = document.getElementById('ota-check-status');
    const installBtn = document.getElementById('btn-ota-install');

    installBtn.disabled = true;
    installBtn.textContent = 'Starting update...';
    statusEl.style.color = 'var(--primary)';
    statusEl.textContent = 'Starting update...';

    try {
      const response = await window.apiFetch('/api/ota', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ action: 'install' })
      });

      renderAvailablePanel(null);
      statusEl.style.color = 'var(--primary)';
      rebootingForOta = (response && response.status === 'rebooting_for_ota');
      transientPollErrors = 0;
      statusEl.textContent = rebootingForOta
        ? 'Restarting into OTA maintenance mode...'
        : ((response && response.msg) ? response.msg : 'OTA update started');
      checkInFlight = true;
      startStatusPolling();
    } catch (error) {
      installBtn.disabled = false;
      installBtn.textContent = 'Confirm Install';
      statusEl.style.color = 'var(--error)';
      const errMsg = (error && error.body && (error.body.error || error.body.msg))
        ? String(error.body.error || error.body.msg)
        : 'Failed to start update.';
      statusEl.textContent = errMsg;
      checkInFlight = false;
      rebootingForOta = false;
    }
  });

  function startStatusPolling() {
    if (statusPollInterval) clearInterval(statusPollInterval);
    statusPollInterval = setInterval(pollOtaStatus, 2000);
    pollOtaStatus();
  }

  function stopStatusPolling() {
    if (statusPollInterval) {
      clearInterval(statusPollInterval);
      statusPollInterval = null;
    }
  }

  async function pollOtaStatus() {
    try {
      const response = await window.apiFetch('/api/ota', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ action: 'status' })
      });

      transientPollErrors = 0;
      const state    = response.state || 'unknown';
      const labelEl  = document.getElementById('ota-progress-label');
      const barEl    = document.getElementById('ota-progress-bar');
      const pctEl    = document.getElementById('ota-progress-pct');
      const statusEl = document.getElementById('ota-check-status');
      const wrapper  = document.getElementById('ota-progress-wrapper');

      // --- States that don't show the progress bar ---
      if (state === 'idle') {
        if (rebootingForOta && response.otaMaintenanceMode === true) {
          wrapper.style.display = 'none';
          statusEl.style.color = 'var(--primary)';
          statusEl.textContent = 'Starting OTA maintenance update...';
          return;
        }
        stopStatusPolling();
        wrapper.style.display = 'none';
        if (response.update_available === true && !checkInFlight) {
          renderAvailablePanel(response);
        } else {
          renderAvailablePanel(null);
        }
        if (checkInFlight) {
          if (response.lastError) {
            statusEl.style.color = 'var(--error)';
            statusEl.textContent = response.lastError;
          } else {
            // Task ran and returned to idle without downloading — firmware is current
            statusEl.style.color = 'var(--success)';
            statusEl.textContent = rebootingForOta ? '✓ Firmware update finished' : '✓ Already up to date';
          }
          checkInFlight = false;
          rebootingForOta = false;
        }
        return;
      }

      if (state === 'checking') {
        // Still querying GitHub — update status text only, no bar yet
        wrapper.style.display = 'none';
        statusEl.style.color = 'var(--primary)';
        statusEl.textContent = 'Checking GitHub...';
        return;
      }

      // --- States that show the progress bar ---
      renderAvailablePanel(null);
      wrapper.style.display = 'block';
      let pct = Math.round((response.progress || 0) * 100);
      let label = state, barColor = 'var(--primary)';

      switch (state) {
        case 'downloading':
          label = 'Downloading firmware...';
          statusEl.style.color = 'var(--primary)';
          statusEl.textContent = 'Update found — downloading...';
          break;
        case 'verifying':
          label = 'Verifying signature...';
          statusEl.style.color = 'var(--primary)';
          statusEl.textContent = 'Verifying signature...';
          break;
        case 'complete':
          pct = 100; label = 'Update complete — rebooting...';
          barColor = 'var(--success)';
          stopStatusPolling();
          checkInFlight = false;
          rebootingForOta = false;
          statusEl.style.color = 'var(--success)';
          statusEl.textContent = 'Update complete! Device is rebooting.';
          window.showRebootOverlay('Applying firmware update…', 'The device will restart with the new firmware.');
          break;
        case 'error':
          pct = 100; label = 'Error: ' + (response.lastError || 'Unknown error');
          barColor = 'var(--error)';
          stopStatusPolling();
          checkInFlight = false;
          rebootingForOta = false;
          wrapper.style.display = 'none';
          statusEl.style.color = 'var(--error)';
          statusEl.textContent = response.lastError || 'OTA update failed.';
          return;
      }

      labelEl.textContent    = label;
      barEl.style.width      = pct + '%';
      barEl.style.background = barColor;
      pctEl.textContent      = pct + '%';

    } catch (error) {
      if (rebootingForOta && transientPollErrors < 20) {
        transientPollErrors++;
        document.getElementById('ota-progress-label').textContent = 'Restarting into OTA maintenance mode...';
        return;
      }
      document.getElementById('ota-progress-label').textContent = 'Connection lost...';
      stopStatusPolling();
      checkInFlight = false;
      rebootingForOta = false;
    }
  }

  // -------------------------------------------------------------------------
  // Card 2: Channel change
  // -------------------------------------------------------------------------
  document.getElementById('ota-channel').addEventListener('change', async (e) => {
    const channel  = e.target.value;
    try {
      await window.apiFetch('/api/ota', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ action: 'setChannel', channel })
      });
      window.showToast('Channel set to ' + channel, 'success');
    } catch (error) {
      window.showToast('Failed to set channel.', 'error');
    }
  });

  // -------------------------------------------------------------------------
  // Card 2: Enable firmware updates toggle
  // -------------------------------------------------------------------------
  const updatesEnabledEl = document.getElementById('ota-updates-enabled');
  if (updatesEnabledEl) {
    updatesEnabledEl.addEventListener('change', async (e) => {
      const enabled  = e.target.checked;

      // Optimistic UI update
      setToggleState(updatesEnabledEl, enabled);

      try {
        await window.apiFetch('/api/ota', {
          method: 'POST',
          headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify({ action: 'setUpdatesEnabled', updatesEnabled: enabled })
        });
        window.showToast('Firmware updates ' + (enabled ? 'enabled' : 'disabled'), 'success');
      } catch (error) {
        window.showToast('Failed to save setting.', 'error');
        setToggleState(updatesEnabledEl, !enabled); // Revert on failure
      }
    });
  }

  // -------------------------------------------------------------------------
  // Card 2: Auto-check toggle
  // -------------------------------------------------------------------------
  const autoCheckEl = document.getElementById('ota-autocheck');
  if (autoCheckEl) {
    autoCheckEl.addEventListener('change', async (e) => {
      const enabled  = e.target.checked;

      // Optimistic UI update
      setToggleState(autoCheckEl, enabled);

      try {
        await window.apiFetch('/api/ota', {
          method: 'POST',
          headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify({ action: 'setAutoCheck', autoCheck: enabled })
        });
        window.showToast('Auto-check ' + (enabled ? 'enabled' : 'disabled'), 'success');
      } catch (error) {
        window.showToast('Failed to save setting.', 'error');
        setToggleState(autoCheckEl, !enabled); // Revert on failure
      }
    });
  }

  // -------------------------------------------------------------------------
  // Card 2: Check on Boot toggle
  // -------------------------------------------------------------------------
  const checkOnBootEl = document.getElementById('ota-check-on-boot');
  if (checkOnBootEl) {
    checkOnBootEl.addEventListener('change', async (e) => {
      const enabled  = e.target.checked;

      // Optimistic UI update
      setToggleState(checkOnBootEl, enabled);

      try {
        await window.apiFetch('/api/ota', {
          method: 'POST',
          headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify({ action: 'setCheckOnBoot', checkOnBoot: enabled })
        });
        window.showToast('Check on Boot ' + (enabled ? 'enabled' : 'disabled'), 'success');
      } catch (error) {
        window.showToast('Failed to save setting.', 'error');
        setToggleState(checkOnBootEl, !enabled); // Revert on failure
      }
    });
  }

  // -------------------------------------------------------------------------
  // Card 2: Daily check hour
  // -------------------------------------------------------------------------
  const checkHourEl = document.getElementById('ota-check-hour');
  if (checkHourEl) {
    checkHourEl.addEventListener('change', async (e) => {
      const hour     = parseInt(e.target.value, 10);
      try {
        await window.apiFetch('/api/ota', {
          method: 'POST',
          headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify({ action: 'setCheckHour', checkHour: hour })
        });
        window.showToast('Daily check set to ' + String(hour).padStart(2, '0') + ':00', 'success');
      } catch (error) {
        window.showToast('Failed to save setting.', 'error');
      }
    });
  }

  // -------------------------------------------------------------------------
  // Card 4: File inputs — show filenames and gate upload button
  // -------------------------------------------------------------------------
  function refreshUploadButton() {
    const binFile = document.getElementById('ota-file-bin').files[0];
    const sigFile = document.getElementById('ota-file-sig').files[0];
    const btn     = document.getElementById('btn-ota-upload');
    const ready   = !!(binFile && sigFile);

    btn.disabled = !ready;
    btn.style.cursor = ready ? 'pointer' : 'not-allowed';
    btn.style.color  = ready ? 'var(--text)' : 'var(--text-muted)';
  }

  document.getElementById('ota-file-bin').addEventListener('change', (e) => {
    document.getElementById('ota-file-bin-name').textContent =
      e.target.files[0] ? e.target.files[0].name : 'No file selected';
    document.getElementById('ota-upload-status').textContent = '';
    refreshUploadButton();
  });

  document.getElementById('ota-file-sig').addEventListener('change', (e) => {
    document.getElementById('ota-file-sig-name').textContent =
      e.target.files[0] ? e.target.files[0].name : 'No file selected';
    document.getElementById('ota-upload-status').textContent = '';
    refreshUploadButton();
  });

  // -------------------------------------------------------------------------
  // Card 4: Signed firmware upload — prepareUpload -> maintenance poll -> /api/ota/upload
  // Uses XMLHttpRequest directly (bypasses ApiQueue) for upload progress tracking.
  // Firmware is rejected server-side if RSA-2048 signature verification fails.
  // -------------------------------------------------------------------------
  document.getElementById('btn-ota-upload').addEventListener('click', async () => {
    const binInput  = document.getElementById('ota-file-bin');
    const sigInput  = document.getElementById('ota-file-sig');
    const statusEl  = document.getElementById('ota-upload-status');
    const wrapper   = document.getElementById('ota-upload-progress-wrapper');
    const barEl     = document.getElementById('ota-upload-progress-bar');
    const pctEl     = document.getElementById('ota-upload-progress-pct');
    const labelEl   = document.getElementById('ota-upload-progress-label');
    const uploadBtn = document.getElementById('btn-ota-upload');

    if (!binInput.files[0] || !sigInput.files[0]) {
      statusEl.style.color = 'var(--error)';
      statusEl.textContent = 'Please select both a .bin and a .sig file.';
      return;
    }

    // Disable button during preparation + upload
    uploadBtn.disabled = true;
    uploadBtn.style.cursor = 'not-allowed';

    // Show progress bar
    wrapper.style.display = 'block';
    barEl.style.width = '0%';
    barEl.style.background = 'var(--primary)';
    pctEl.textContent = '0%';
    labelEl.textContent = 'Preparing OTA maintenance mode...';
    statusEl.style.color = 'var(--primary)';
    statusEl.textContent = 'Preparing OTA maintenance mode...';

    try {
      const prepareRes = await window.apiFetch('/api/ota', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ action: 'prepareUpload' })
      });

      const alreadyReady = !!(prepareRes && prepareRes.otaMaintenanceMode === true);
      if (!alreadyReady) {
        labelEl.textContent = 'Restarting into OTA maintenance mode...';
        statusEl.textContent = 'Restarting into OTA maintenance mode...';

        let ready = false;
        const deadline = Date.now() + 30000;
        while (Date.now() < deadline) {
          await new Promise((resolve) => setTimeout(resolve, 1000));
          try {
            const otaState = await window.apiFetch('/api/ota');
            if (otaState && otaState.otaMaintenanceMode === true &&
                (!otaState.otaBootIntent || otaState.otaBootIntent === 'upload')) {
              ready = true;
              break;
            }
          } catch (pollErr) {
            // Tolerate transient connection refused / network errors while device reboots
          }
        }
        if (!ready) {
          throw new Error('Timed out waiting for OTA maintenance mode.');
        }
      }
    } catch (prepareErr) {
      barEl.style.background = 'var(--error)';
      labelEl.textContent = 'Failed';
      statusEl.style.color = 'var(--error)';
      statusEl.textContent = (prepareErr && prepareErr.body && (prepareErr.body.msg || prepareErr.body.error))
        ? String(prepareErr.body.msg || prepareErr.body.error)
        : (prepareErr && prepareErr.message ? prepareErr.message : 'Failed to prepare OTA maintenance mode.');
      uploadBtn.disabled = false;
      uploadBtn.style.cursor = '';
      refreshUploadButton();
      return;
    }

    const formData = new FormData();
    formData.append('signature',  sigInput.files[0]);
    formData.append('firmware',   binInput.files[0]);

    labelEl.textContent = 'Uploading firmware...';
    statusEl.style.color = 'var(--primary)';
    statusEl.textContent = '';

    const xhr = new XMLHttpRequest();
    xhr.open('POST', '/api/ota/upload', true);
    xhr.timeout = 120000; // 120 second timeout

    // --- Upload progress ---
    xhr.upload.onprogress = function(e) {
      if (e.lengthComputable) {
        const pct = Math.round((e.loaded / e.total) * 100);
        barEl.style.width = pct + '%';
        pctEl.textContent = pct + '%';
        const kb = Math.round(e.loaded / 1024);
        const totalKb = Math.round(e.total / 1024);
        labelEl.textContent = 'Uploading... ' + kb + ' / ' + totalKb + ' KB';
      }
    };

    // --- Upload complete (sent) — now waiting for server verification ---
    xhr.upload.onload = function() {
      barEl.style.width = '100%';
      pctEl.textContent = '100%';
      labelEl.textContent = 'Verifying signature & writing to flash...';
      barEl.style.background = 'var(--warning)';
      statusEl.style.color = 'var(--text-muted)';
      statusEl.textContent = 'Please do not disconnect.';
    };

    // --- Server response ---
    xhr.onload = function() {
      var result;
      try { result = JSON.parse(xhr.responseText); } catch(e) { result = {}; }

      if (xhr.status >= 200 && xhr.status < 300) {
        barEl.style.background = 'var(--success)';
        labelEl.textContent = 'Complete!';
        statusEl.style.color = 'var(--success)';
        statusEl.textContent = result.msg || 'Firmware verified and flashed — rebooting.';
        binInput.value = '';
        sigInput.value = '';
        document.getElementById('ota-file-bin-name').textContent = 'No file selected';
        document.getElementById('ota-file-sig-name').textContent = 'No file selected';
        window.showRebootOverlay('Applying firmware update…', 'The device will restart with the new firmware.');
      } else {
        barEl.style.background = 'var(--error)';
        labelEl.textContent = 'Failed';
        statusEl.style.color = 'var(--error)';
        statusEl.textContent = result.msg || ('HTTP ' + xhr.status + ' — upload rejected.');
      }
      uploadBtn.disabled = false;
      uploadBtn.style.cursor = '';
      refreshUploadButton();
    };

    // --- Network error ---
    xhr.onerror = function() {
      barEl.style.background = 'var(--error)';
      labelEl.textContent = 'Network error';
      statusEl.style.color = 'var(--error)';
      statusEl.textContent = 'Upload failed — check device connection.';
      uploadBtn.disabled = false;
      uploadBtn.style.cursor = '';
      refreshUploadButton();
    };

    // --- Timeout ---
    xhr.ontimeout = function() {
      barEl.style.background = 'var(--error)';
      labelEl.textContent = 'Timeout';
      statusEl.style.color = 'var(--error)';
      statusEl.textContent = 'Upload timed out after 120 seconds.';
      uploadBtn.disabled = false;
      uploadBtn.style.cursor = '';
      refreshUploadButton();
    };

    xhr.send(formData);
  });

  // -------------------------------------------------------------------------
  // Card 4: Rollback with typed confirmation
  // -------------------------------------------------------------------------
  document.getElementById('btn-ota-rollback').addEventListener('click', async () => {
    const btn   = document.getElementById('btn-ota-rollback');
    const input = prompt('Type ROLLBACK to confirm firmware rollback:');
    if (input !== 'ROLLBACK') return;

    btn.textContent = 'Rolling back...';
    btn.disabled    = true;

    try {
      await window.apiFetch('/api/ota', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ action: 'rollback', confirm: 'ROLLBACK' })
      });
    } catch (error) {
      // Expected — device reboots, connection drops
    }
    window.showRebootOverlay('Rolling back firmware…', 'The device will restart with the previous firmware version.');
  });

  // -------------------------------------------------------------------------
  // Tab activation
  // -------------------------------------------------------------------------
  window.addEventListener('tab-changed', (e) => {
    if (e.detail === 'tab-ota') loadStatus();
  });

  if (container.classList.contains('tab-content--active')) loadStatus();
})();
