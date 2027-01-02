import fs from 'fs';
import path from 'path';
import { test, expect, Page } from '@playwright/test';

const TEMPLATE_WEB_DIR = path.resolve(__dirname, '..', '..', '..', 'template-app', 'web');
const STARTER_FAVICON_SVG = fs.readFileSync(path.join(TEMPLATE_WEB_DIR, 'favicon.svg'));

const MOCK_TABS = [
  { name: 'WiFi',   id: 'wifi',   parent: null,     order: 0   },
  { name: 'System', id: 'system', parent: null,     order: 100 },
  { name: 'Status', id: 'system', parent: 'System', order: 0   },
];

const MOCK_SYSTEM = {
  firmware_version: '1.0.0-test',
  sdk_version: 'v5.4.1',
  chip_model: 'ESP32-S3',
  ap_mode: false,
  heap_total: 249856,
  heap_free: 124928,
  heap_min_free: 45000,
  heap_max_alloc: 110000,
  storage_used: 786432,
  storage_total: 1048576,
};

const MOCK_WIFI_STATUS = {
  mode: 'STA',
  ssid: 'TestNetwork',
  ip: '192.168.1.100',
  rssi: -55,
  passExists: true,
  ap_mode: false,
};

async function setupRoutes(
  page: Page,
  appInfo: Record<string, string>,
  authStatus: Record<string, unknown>,
) {
  await page.route('**/api/app', route => route.fulfill({ json: appInfo }));
  await page.route('**/api/auth/status', route => route.fulfill({ json: authStatus }));
  await page.route('**/api/tabs', route => route.fulfill({ json: MOCK_TABS }));
  await page.route('**/api/system', route => route.fulfill({ json: MOCK_SYSTEM }));
  await page.route('**/api/wifi/status', route => route.fulfill({ json: MOCK_WIFI_STATUS }));
  await page.route('**/api/wifi/scan', route => route.fulfill({ json: { networks: [] } }));
}

async function bootPortal(page: Page) {
  await page.goto('/');
  await page.waitForFunction(() => (window as any).apiFetch !== undefined);
  await expect(page.locator('body')).toHaveClass(/portal-ready/);
}

test.describe('Login Overlay Branding', () => {
  test('renders app title and brand_icon while hiding padlock fallback', async ({ page }) => {
    await setupRoutes(
      page,
      { name: 'Branded Secure App', version: '1.0.0', brand_icon: '/favicon.svg' },
      { enabled: true, passwordSet: true, sessionValid: false, sessionActive: false },
    );
    await page.route('**/favicon.svg', route => route.fulfill({
      status: 200,
      contentType: 'image/svg+xml',
      body: STARTER_FAVICON_SVG,
    }));

    await bootPortal(page);

    const overlay = page.locator('#login-overlay');
    await expect(overlay).toBeVisible();
    await expect(overlay).not.toHaveClass(/login-overlay--hidden/);
    await expect(page.locator('#login-title')).toHaveText('Branded Secure App');

    const brandIcon = page.locator('#login-brand-icon');
    const fallbackSvg = page.locator('#login-fallback-icon');
    await expect(brandIcon).toBeVisible();
    await expect(brandIcon).toHaveAttribute('src', '/favicon.svg');
    const metrics = await brandIcon.evaluate((el: HTMLImageElement) => ({
      complete: el.complete,
      naturalWidth: el.naturalWidth,
      width: el.getBoundingClientRect().width,
      height: el.getBoundingClientRect().height,
    }));
    expect(metrics.complete).toBe(true);
    expect(metrics.naturalWidth).toBeGreaterThan(0);
    expect(metrics.width).toBe(48);
    expect(metrics.height).toBe(48);
    await expect(fallbackSvg).toBeHidden();
  });

  test('text-only app shows app title and padlock fallback icon', async ({ page }) => {
    await setupRoutes(
      page,
      { name: 'Text Secure App', version: '1.0.0' },
      { enabled: true, passwordSet: true, sessionValid: false, sessionActive: false },
    );

    await bootPortal(page);

    await expect(page.locator('#login-overlay')).toBeVisible();
    await expect(page.locator('#login-title')).toHaveText('Text Secure App');
    await expect(page.locator('#login-brand-icon')).toBeHidden();
    expect(await page.locator('#login-brand-icon').getAttribute('src')).toBeNull();
    await expect(page.locator('#login-fallback-icon')).toBeVisible();
  });

  test('broken brand_icon restores padlock fallback on error', async ({ page }) => {
    await setupRoutes(
      page,
      { name: 'Broken Login Icon App', version: '1.0.0', brand_icon: '/missing-login-icon.svg' },
      { enabled: true, passwordSet: true, sessionValid: false, sessionActive: false },
    );
    await page.route('**/missing-login-icon.svg', route => route.fulfill({
      status: 404,
      body: 'Not Found',
    }));

    await bootPortal(page);

    await expect(page.locator('#login-overlay')).toBeVisible();
    await expect(page.locator('#login-title')).toHaveText('Broken Login Icon App');
    await expect(page.locator('#login-brand-icon')).toBeHidden();
    expect(await page.locator('#login-brand-icon').getAttribute('src')).toBeNull();
    await expect(page.locator('#login-fallback-icon')).toBeVisible();
  });

  test('re-syncs branding when login overlay opens via 401 interceptor', async ({ page }) => {
    await setupRoutes(
      page,
      { name: 'Late Auth App', version: '1.0.0', brand_icon: '/favicon.svg' },
      { enabled: true, passwordSet: true, sessionValid: true, sessionActive: true },
    );
    await page.route('**/favicon.svg', route => route.fulfill({
      status: 200,
      contentType: 'image/svg+xml',
      body: STARTER_FAVICON_SVG,
    }));

    await bootPortal(page);
    await expect(page.locator('#login-overlay')).toBeHidden();

    // Simulate a subsequent 401 triggering showLoginOverlay()
    await page.route('**/api/protected-check', route => route.fulfill({ status: 401, json: { error: 'unauthorized' } }));
    await page.evaluate(() => {
      // Mutate #login-title back to default to prove showLoginOverlay re-syncs
      const title = document.getElementById('login-title');
      if (title) title.textContent = 'ESP32 App Foundation';
      (window as any).apiFetch('/api/protected-check').catch(() => {});
    });

    await expect(page.locator('#login-overlay')).toBeVisible();
    await expect(page.locator('#login-title')).toHaveText('Late Auth App');
    await expect(page.locator('#login-brand-icon')).toBeVisible();
    await expect(page.locator('#login-fallback-icon')).toBeHidden();
  });
});
