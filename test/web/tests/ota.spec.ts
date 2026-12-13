import { test, expect, Page } from '@playwright/test';

// ---------------------------------------------------------------------------
// Mock data
// ---------------------------------------------------------------------------

// The `script` field is load-bearing, not decoration. Since the portal asset
// decentralisation (#96), app.js discovers optional-module JS from /api/tabs and
// injects it — a tab whose fixture omits `script` renders an empty panel, and
// every assertion against its contents times out. Values must match what the
// firmware's IWebContributor::getTabScript() actually returns.
const MOCK_TABS = [
  { name: 'WiFi',   id: 'wifi',   parent: null,     order: 0   },
  { name: 'System', id: 'system', parent: null,     order: 100 },
  { name: 'Status', id: 'system', parent: 'System', order: 0   },
  { name: 'Keys',   id: 'keys',   parent: 'System', order: 1   },
  { name: 'MCP',    id: 'mcp',    parent: 'System', order: 2, script: '/mcp.js' },
  { name: 'Backup', id: 'backup', parent: 'System', order: 3   },
  { name: 'OTA',    id: 'ota',    parent: 'System', order: 4, script: '/ota.js' },
];

const MOCK_SYSTEM = {
  firmware_version: '1.0.0-test',
  build_serial: '20260601-001',
  sdk_version: 'v5.4.1',
  chip_model: 'ESP32-S3',
  chip_revision: 1,
  chip_cores: 2,
  flash_size: 8388608,
  partition: 'app0',
  uptime: 3661,
  chip_temp: 48.5,
  heap_total: 249856,
  heap_free: 124928,
  heap_min_free: 45000,
  heap_max_alloc: 110000,
  psram_total: 2097152,
  psram_free: 1800000,
  storage_used: 786432,
  storage_total: 1048576,
  ap_mode: false,
};

const MOCK_WIFI_STATUS = {
  mode: 'STA',
  ssid: 'TestNetwork',
  ip: '192.168.1.100',
  rssi: -55,
  passExists: true,
  ap_mode: false,
};

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

async function bootAndNavigateToOta(page: Page, systemOverrides: Record<string, any> = {}) {
  await page.route('**/api/app', route => route.fulfill({ json: { name: 'Foundation Test App' } }));
  await page.route('**/api/tabs', route => route.fulfill({ json: MOCK_TABS }));
  await page.route('**/api/system', route => route.fulfill({ json: { ...MOCK_SYSTEM, ...systemOverrides } }));
  await page.route('**/api/wifi/status', route => route.fulfill({ json: MOCK_WIFI_STATUS }));
  await page.route('**/api/wifi/scan', route => route.fulfill({ json: { networks: [] } }));

  await page.goto('/');
  await page.waitForFunction(() => (window as any).apiFetch !== undefined);
  await expect(page.locator('body')).toHaveClass(/portal-ready/);

  // Navigate to System → OTA
  await page.locator('#bottom-nav [data-target="tab-system"]').click();
  await expect(page.locator('#pill-bar')).toBeVisible();
  await page.locator('#pill-bar .pill-btn[data-target="tab-ota"]').click();
  await expect(page.locator('#tab-ota')).toHaveClass(/tab-content--active/);
}

// ---------------------------------------------------------------------------
// Tests
// ---------------------------------------------------------------------------

test.describe('OTA Update Sub-pill', () => {
  test('firmware info card renders plain version without release notes URL and falls back to sys.partition', async ({ page }) => {
    await page.route('**/api/ota', route => {
      const body = route.request().postDataJSON();
      if (body && body.action === 'status') {
        return route.fulfill({ json: { state: 'idle', version: '1.0.0-test', channel: 'stable', boardId: 'esp32s3nano' } });
      }
      return route.fulfill({ json: { status: 'ok' } });
    });

    await bootAndNavigateToOta(page);

    const firmwareInfo = page.locator('#ota-firmware-info');
    await expect(firmwareInfo).toContainText('v1.0.0-test');
    await expect(firmwareInfo).toContainText('app0');
    expect(await firmwareInfo.locator('a[href*="releases"]').count()).toBe(0);
    await expect(firmwareInfo.locator('a')).toHaveCount(0);
  });

  test('firmware info card renders release notes link from /api/ota and prefers ota_running_partition', async ({ page }) => {
    await page.route('**/api/ota', route => {
      const body = route.request().postDataJSON();
      if (body && body.action === 'status') {
        return route.fulfill({
          json: {
            state: 'idle',
            version: '1.0.0-test',
            release_notes_url: 'https://example.com/releases/{version}',
          },
        });
      }
      return route.fulfill({ json: { status: 'ok' } });
    });

    await bootAndNavigateToOta(page, { ota_running_partition: 'app1', partition: 'app0' });

    const firmwareInfo = page.locator('#ota-firmware-info');
    await expect(firmwareInfo).toContainText('app1');
    await expect(firmwareInfo).not.toContainText('app0');

    const versionLink = firmwareInfo.locator('a[href*="releases"]');
    await expect(versionLink).toHaveText('v1.0.0-test');
    await expect(versionLink).toHaveAttribute('href', 'https://example.com/releases/v1.0.0-test');
    await expect(versionLink).toHaveAttribute('target', '_blank');
    await expect(versionLink).toHaveAttribute('rel', 'noopener noreferrer');
  });

  test('firmware info card renders release notes link from /api/system when /api/ota omits it', async ({ page }) => {
    await page.route('**/api/ota', route => {
      const body = route.request().postDataJSON();
      if (body && body.action === 'status') {
        return route.fulfill({ json: { state: 'idle', version: '1.0.0-test' } });
      }
      return route.fulfill({ json: { status: 'ok' } });
    });

    await bootAndNavigateToOta(page, { release_notes_url: 'https://example.com/releases/{version}' });

    const firmwareInfo = page.locator('#ota-firmware-info');
    const versionLink = firmwareInfo.locator('a[href*="releases"]');
    await expect(versionLink).toHaveText('v1.0.0-test');
    await expect(versionLink).toHaveAttribute('href', 'https://example.com/releases/v1.0.0-test');
    await expect(versionLink).toHaveAttribute('target', '_blank');
    await expect(versionLink).toHaveAttribute('rel', 'noopener noreferrer');
  });

  test('channel selector includes rc option and posts setChannel rc', async ({ page }) => {
    let setChannelPayload: any = null;
    await page.route('**/api/ota', route => {
      const body = route.request().postDataJSON();
      if (body && body.action === 'status') {
        return route.fulfill({ json: { state: 'idle', channel: 'stable' } });
      }
      if (body && body.action === 'setChannel') {
        setChannelPayload = body;
      }
      return route.fulfill({ json: { status: 'ok' } });
    });

    await bootAndNavigateToOta(page);

    const channelSelect = page.locator('#ota-channel');
    await expect(channelSelect.locator('option[value="rc"]')).toHaveCount(1);
    await channelSelect.selectOption('rc');

    await expect.poll(() => setChannelPayload).toEqual({ action: 'setChannel', channel: 'rc' });
  });

  test('DRAM headroom warning shows when heap_max_alloc < ota_stack_bytes without PSRAM fallback claim', async ({ page }) => {
    await page.route('**/api/ota', route => {
      const body = route.request().postDataJSON();
      if (body && body.action === 'status') {
        return route.fulfill({
          json: {
            state: 'idle',
            dram_free_bytes: 50000,
            dram_max_alloc_bytes: 12000,
            ota_stack_bytes: 16384,
          },
        });
      }
      return route.fulfill({ json: { status: 'ok' } });
    });

    await bootAndNavigateToOta(page, { heap_max_alloc: 12000 });

    const warning = page.locator('#ota-low-memory-warning');
    await expect(warning).toBeVisible();
    await expect(warning).toContainText('Largest free DRAM block: 12 KB');
    await expect(warning).not.toContainText('PSRAM fallback enabled');
  });

  test('DRAM headroom warning stays hidden when heap_max_alloc >= ota_stack_bytes', async ({ page }) => {
    await page.route('**/api/ota', route => {
      const body = route.request().postDataJSON();
      if (body && body.action === 'status') {
        return route.fulfill({
          json: {
            state: 'idle',
            dram_free_bytes: 8000,
            dram_max_alloc_bytes: 8000,
            ota_stack_bytes: 16384,
          },
        });
      }
      return route.fulfill({ json: { status: 'ok' } });
    });

    await bootAndNavigateToOta(page, { heap_max_alloc: 24000 });

    await expect(page.locator('#ota-low-memory-warning')).toBeHidden();
  });

  test('HTML-escapes ota.lastError to prevent XSS injection', async ({ page }) => {
    const xssPayload = '<img id="xss-probe" src=x onerror="window.__xss=1">';
    await page.route('**/api/ota', route => {
      const body = route.request().postDataJSON();
      if (body && body.action === 'status') {
        return route.fulfill({
          json: {
            state: 'error',
            lastError: xssPayload,
          },
        });
      }
      return route.fulfill({ json: { status: 'ok' } });
    });

    await bootAndNavigateToOta(page);

    const firmwareInfo = page.locator('#ota-firmware-info');
    await expect(firmwareInfo).toContainText(xssPayload);
    expect(await page.locator('#xss-probe').count()).toBe(0);
    expect(await page.evaluate(() => (window as any).__xss)).toBeUndefined();
  });

  test('two-step check -> confirm install -> download/verify/complete + reboot overlay', async ({ page }) => {
    let installPayload: any = null;
    let statusPollCount = 0;

    await page.route('**/api/ota/check', route => {
      return route.fulfill({
        json: {
          status: 'ok',
          update_available: true,
          version: '1.0.0-test',
          available_version: 'v2.1.0',
          channel: 'beta',
          security_version: 2,
          size: 1258291,
          release_notes_url: 'https://example.com/releases/tag/v2.1.0',
        },
      });
    });

    await page.route('**/api/ota', route => {
      const body = route.request().postDataJSON();
      if (body && body.action === 'install') {
        installPayload = body;
        return route.fulfill({ json: { status: 'ok', msg: 'OTA update started' } });
      }
      if (body && body.action === 'status') {
        // Initial loadStatus() occurs before installPayload is set
        if (!installPayload) {
          return route.fulfill({ json: { state: 'idle', version: '1.0.0-test', channel: 'beta', update_available: false } });
        }
        statusPollCount++;
        if (statusPollCount === 1) {
          return route.fulfill({ json: { state: 'downloading', progress: 0.45 } });
        }
        if (statusPollCount === 2) {
          return route.fulfill({ json: { state: 'verifying', progress: 1.0 } });
        }
        return route.fulfill({ json: { state: 'complete', progress: 1.0 } });
      }
      return route.fulfill({ json: { status: 'ok' } });
    });

    await bootAndNavigateToOta(page);

    const checkBtn = page.locator('#btn-ota-check');
    const statusEl = page.locator('#ota-check-status');
    const panel = page.locator('#ota-available-panel');
    const installBtn = page.locator('#btn-ota-install');

    // Step 1: Check for updates -> shows #ota-available-panel, does NOT start download
    await checkBtn.click();
    await expect(statusEl).toContainText('Update available');
    await expect(panel).toBeVisible();
    await expect(panel).toContainText('v2.1.0');
    await expect(panel.locator('a[href="https://example.com/releases/tag/v2.1.0"]')).toHaveText('v2.1.0');
    await expect(panel).toContainText('beta');
    await expect(panel).toContainText('2');
    await expect(panel).toContainText('1.20 MB');
    await expect(installBtn).toHaveText('Confirm Install');
    await expect(page.locator('#ota-progress-wrapper')).toBeHidden();
    expect(installPayload).toBeNull();

    // Step 2: Confirm Install -> POST /api/ota {action:'install'} -> polls downloading -> verifying -> complete
    await installBtn.click();
    await expect.poll(() => installPayload).toEqual({ action: 'install' });
    await expect(panel).toBeHidden();
    await expect(page.locator('#ota-progress-wrapper')).toBeVisible();
    await expect(page.locator('#ota-progress-label')).toContainText('Downloading firmware...');
    await expect(page.locator('#ota-progress-pct')).toHaveText('45%');

    await expect(page.locator('#ota-progress-label')).toContainText('Verifying signature...', { timeout: 6000 });
    await expect(statusEl).toContainText('Update complete! Device is rebooting.', { timeout: 8000 });
    await expect(page.locator('#reboot-overlay')).toHaveClass(/reboot-overlay--visible/, { timeout: 8000 });
  });

  test('check for update — up-to-date hides available panel and progress bar', async ({ page }) => {
    await page.route('**/api/ota/check', route => {
      return route.fulfill({
        json: {
          status: 'ok',
          update_available: false,
          version: '1.0.0-test',
          available_version: '',
          channel: 'stable',
        },
      });
    });

    await page.route('**/api/ota', route => {
      const body = route.request().postDataJSON();
      if (body && body.action === 'status') {
        return route.fulfill({ json: { state: 'idle', lastError: '', update_available: false } });
      }
      return route.fulfill({ json: { status: 'ok' } });
    });

    await bootAndNavigateToOta(page);

    await page.locator('#btn-ota-check').click();
    await expect(page.locator('#ota-check-status')).toContainText('Already up to date');
    await expect(page.locator('#ota-available-panel')).toBeHidden();
    await expect(page.locator('#ota-progress-wrapper')).toBeHidden();
  });

  test('loadStatus pre-populated update_available renders available panel on load', async ({ page }) => {
    await page.route('**/api/ota', route => {
      const body = route.request().postDataJSON();
      if (body && body.action === 'status') {
        return route.fulfill({
          json: {
            state: 'idle',
            version: '1.0.0-test',
            channel: 'stable',
            update_available: true,
            available_version: 'v1.9.0',
            available_channel: 'stable',
            available_security_version: 3,
            available_size: 524288,
            available_release_notes_url: 'https://example.com/releases/tag/v1.9.0',
          },
        });
      }
      return route.fulfill({ json: { status: 'ok' } });
    });

    await bootAndNavigateToOta(page);

    const panel = page.locator('#ota-available-panel');
    await expect(panel).toBeVisible();
    await expect(panel.locator('a[href="https://example.com/releases/tag/v1.9.0"]')).toHaveText('v1.9.0');
    await expect(panel).toContainText('stable');
    await expect(panel).toContainText('3');
    await expect(panel).toContainText('512 KB');
    await expect(page.locator('#btn-ota-install')).toHaveText('Confirm Install');
  });

  test('HTML-escapes available_version and available_channel in available panel', async ({ page }) => {
    const xssVer = '<img id="xss-ver" src=x onerror="window.__xssAvail=1">';
    const xssCh = '<svg onload="window.__xssAvail=2">beta';
    await page.route('**/api/ota/check', route => {
      return route.fulfill({
        json: {
          status: 'ok',
          update_available: true,
          available_version: xssVer,
          available_channel: xssCh,
          security_version: 1,
          size: 102400,
        },
      });
    });

    await page.route('**/api/ota', route => {
      const body = route.request().postDataJSON();
      if (body && body.action === 'status') {
        return route.fulfill({ json: { state: 'idle', version: '1.0.0-test' } });
      }
      return route.fulfill({ json: { status: 'ok' } });
    });

    await bootAndNavigateToOta(page);
    await page.locator('#btn-ota-check').click();

    const panel = page.locator('#ota-available-panel');
    await expect(panel).toBeVisible();
    await expect(panel).toContainText(xssVer);
    await expect(panel).toContainText(xssCh);
    expect(await page.locator('#xss-ver').count()).toBe(0);
    expect(await page.evaluate(() => (window as any).__xssAvail)).toBeUndefined();
  });

  test('manual upload — requires .bin + .sig, prepareUpload -> poll maintenance -> FormData POST to /api/ota/upload', async ({ page }) => {
    let prepareUploadCalled = false;
    let getPollCount = 0;
    let uploadPostReceived = false;

    await page.route('**/api/ota', route => {
      if (route.request().method() === 'GET') {
        getPollCount++;
        if (getPollCount === 1) {
          // Simulate transient reboot connection error on first poll
          return route.abort('connectionrefused');
        }
        return route.fulfill({
          json: {
            status: 'ready',
            otaMaintenanceMode: true,
            otaBootIntent: 'upload',
            uploadWindowRemainingSec: 120,
          },
        });
      }
      const body = route.request().postDataJSON();
      if (body && body.action === 'status') {
        return route.fulfill({ json: { state: 'idle', version: '1.0.0-test', otaMaintenanceMode: false } });
      }
      if (body && body.action === 'prepareUpload') {
        prepareUploadCalled = true;
        return route.fulfill({ status: 202, json: { status: 'rebooting_for_upload', timeoutSec: 120 } });
      }
      return route.fulfill({ json: { status: 'ok' } });
    });

    await page.route('**/api/ota/upload', route => {
      uploadPostReceived = true;
      return route.fulfill({ json: { status: 'ok', msg: 'Firmware verified and flashed — rebooting' } });
    });

    await bootAndNavigateToOta(page);

    // Open the Advanced drawer (collapsed by default since WO2)
    // Scope to #tab-ota to avoid ambiguity with other tabs' advanced drawers
    await page.locator('#tab-ota article.advanced-drawer details').evaluate((el: HTMLDetailsElement) => { el.open = true; });

    // Button should be disabled until both files selected
    const uploadBtn = page.locator('#btn-ota-upload');
    await expect(uploadBtn).toBeDisabled();

    // Set the .bin file
    await page.locator('#ota-file-bin').setInputFiles({
      name: 'firmware.bin',
      mimeType: 'application/octet-stream',
      buffer: Buffer.from([0xE9, 0x01, 0x02, 0x03]),
    });

    // Button still disabled — sig not provided yet
    await expect(uploadBtn).toBeDisabled();

    // Set the .sig file
    await page.locator('#ota-file-sig').setInputFiles({
      name: 'firmware.sig',
      mimeType: 'application/octet-stream',
      buffer: Buffer.from([0xAA, 0xBB, 0xCC, 0xDD]),
    });

    // Now button should be enabled
    await expect(uploadBtn).toBeEnabled();

    // Click Upload Firmware -> prepareUpload (202) -> polls GET /api/ota -> uploads
    await uploadBtn.click();

    await expect.poll(() => prepareUploadCalled).toBe(true);
    await expect(page.locator('#ota-upload-status')).toContainText('verified', { timeout: 10000 });
    expect(getPollCount).toBeGreaterThanOrEqual(2);
    expect(uploadPostReceived).toBe(true);
  });

  test('manual upload — already in maintenance mode skips polling and surfaces upload rejection', async ({ page }) => {
    let getPollCount = 0;

    await page.route('**/api/ota', route => {
      if (route.request().method() === 'GET') {
        getPollCount++;
        return route.fulfill({ json: { status: 'ready', otaMaintenanceMode: true } });
      }
      const body = route.request().postDataJSON();
      if (body && body.action === 'status') {
        return route.fulfill({
          json: {
            state: 'idle',
            version: '1.0.0-test',
            otaMaintenanceMode: true,
            otaBootIntent: 'upload',
            uploadWindowRemainingSec: 95,
          },
        });
      }
      if (body && body.action === 'prepareUpload') {
        return route.fulfill({ status: 200, json: { status: 'ready', otaMaintenanceMode: true } });
      }
      return route.fulfill({ json: { status: 'ok' } });
    });

    await page.route('**/api/ota/upload', route => {
      return route.fulfill({
        status: 403,
        json: { status: 'error', msg: 'Signature verification failed — firmware rejected' },
      });
    });

    await bootAndNavigateToOta(page);
    await expect(page.locator('#ota-firmware-info')).toContainText('OTA Maintenance (upload)');

    await page.locator('#tab-ota article.advanced-drawer details').evaluate((el: HTMLDetailsElement) => { el.open = true; });
    await page.locator('#ota-file-bin').setInputFiles({
      name: 'firmware.bin',
      mimeType: 'application/octet-stream',
      buffer: Buffer.from([0xE9, 0x01, 0x02, 0x03]),
    });
    await page.locator('#ota-file-sig').setInputFiles({
      name: 'firmware.sig',
      mimeType: 'application/octet-stream',
      buffer: Buffer.from([0xAA, 0xBB, 0xCC, 0xDD]),
    });

    await page.locator('#btn-ota-upload').click();

    await expect(page.locator('#ota-upload-status')).toContainText('Signature verification failed');
    expect(getPollCount).toBe(0);
  });

  test('rollback button requires ROLLBACK confirmation prompt', async ({ page }) => {
    let rollbackPostReceived = false;
    await page.route('**/api/ota', route => {
      if (route.request().method() === 'POST') {
        const data = route.request().postDataJSON();
        if (data && data.action === 'rollback' && data.confirm === 'ROLLBACK') {
          rollbackPostReceived = true;
        }
      }
      return route.fulfill({ json: { status: 'ok' } });
    });

    await bootAndNavigateToOta(page);

    // Open the Advanced drawer (collapsed by default since WO2)
    // Scope to #tab-ota to avoid ambiguity with other tabs' advanced drawers
    await page.locator('#tab-ota article.advanced-drawer details').evaluate((el: HTMLDetailsElement) => { el.open = true; });

    const rollbackBtn = page.locator('#btn-ota-rollback');
    await expect(rollbackBtn).toContainText('Rollback to Previous');

    // Handle prompt
    page.on('dialog', async dialog => {
      expect(dialog.type()).toBe('prompt');
      await dialog.accept('ROLLBACK');
    });

    await rollbackBtn.click();
    await expect(rollbackBtn).toContainText('Rolling back...');
    await expect(rollbackBtn).toBeDisabled();
    expect(rollbackPostReceived).toBe(true);
  });

  test('error state — POST /api/ota/check fails, shows error and hides available panel', async ({ page }) => {
    await page.route('**/api/ota/check', route => {
      return route.fulfill({ status: 500, json: { status: 'error', error: 'Manifest fetch/verify failed for all URLs' } });
    });

    await page.route('**/api/ota', route => {
      const body = route.request().postDataJSON();
      if (body && body.action === 'status') {
        return route.fulfill({ json: { state: 'idle', version: '1.0.0-test' } });
      }
      return route.fulfill({ json: { status: 'ok' } });
    });

    await bootAndNavigateToOta(page);

    const checkBtn = page.locator('#btn-ota-check');
    await checkBtn.click();

    await expect(page.locator('#ota-check-status')).toContainText('Manifest fetch/verify failed for all URLs');
    await expect(page.locator('#ota-available-panel')).toBeHidden();
  });

  test('pull-OTA confirm install keeps polling when maintenance boot initially reports state idle', async ({ page }) => {
    let installTriggered = false;
    let postInstallPollCount = 0;

    await page.route('**/api/ota', route => {
      const body = route.request().postDataJSON();
      if (body && body.action === 'install') {
        installTriggered = true;
        return route.fulfill({ status: 202, json: { status: 'rebooting_for_ota' } });
      }
      if (body && body.action === 'status') {
        if (!installTriggered) {
          return route.fulfill({
            json: {
              state: 'idle',
              version: '1.0.0-test',
              channel: 'stable',
              otaMaintenanceMode: false,
              update_available: true,
              available_version: 'v2.1.0',
              available_channel: 'stable',
            },
          });
        }
        postInstallPollCount++;
        if (postInstallPollCount === 1) {
          return route.fulfill({
            json: {
              state: 'idle',
              otaMaintenanceMode: true,
              otaBootIntent: 'pull',
            },
          });
        }
        return route.fulfill({
          json: {
            state: 'idle',
            otaMaintenanceMode: false,
            version: '2.1.0',
          },
        });
      }
      return route.fulfill({ json: { status: 'ok' } });
    });

    await bootAndNavigateToOta(page);

    const statusEl = page.locator('#ota-check-status');
    const installBtn = page.locator('#btn-ota-install');
    await expect(page.locator('#ota-available-panel')).toBeVisible();

    await installBtn.click();

    await expect(statusEl).toContainText('Starting OTA maintenance update...');
    await expect(page.locator('#ota-progress-wrapper')).toBeHidden();
    await expect(statusEl).toContainText('Firmware update finished', { timeout: 6000 });
    expect(postInstallPollCount).toBe(2);
  });
});
