import fs from 'fs';
import path from 'path';
import { test, expect, Page } from '@playwright/test';

const TEMPLATE_WEB_DIR = path.resolve(__dirname, '..', '..', '..', 'template-app', 'web');
const STARTER_FAVICON_SVG = fs.readFileSync(path.join(TEMPLATE_WEB_DIR, 'favicon.svg'));
const STARTER_FAVICON_ICO = fs.readFileSync(path.join(TEMPLATE_WEB_DIR, 'favicon.ico'));
const STARTER_ICON_192 = fs.readFileSync(path.join(TEMPLATE_WEB_DIR, 'icon-192.png'));
const STARTER_MANIFEST = fs.readFileSync(path.join(TEMPLATE_WEB_DIR, 'manifest.webmanifest'));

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

const MOCK_AUTH_STATUS = {
  enabled: false,
  passwordSet: false,
  sessionActive: false,
};

async function setupCoreRoutes(page: Page, appInfo: Record<string, string>) {
  await page.route('**/api/app', route => route.fulfill({ json: appInfo }));
  await page.route('**/api/auth/status', route => route.fulfill({ json: MOCK_AUTH_STATUS }));
  await page.route('**/api/tabs', route => route.fulfill({ json: MOCK_TABS }));
  await page.route('**/api/system', route => route.fulfill({ json: MOCK_SYSTEM }));
  await page.route('**/api/wifi/status', route => route.fulfill({ json: MOCK_WIFI_STATUS }));
  await page.route('**/api/wifi/scan', route => route.fulfill({ json: { networks: [] } }));
}

async function setupStarterAssetRoutes(page: Page) {
  await page.route('**/favicon.svg', route => route.fulfill({
    status: 200,
    contentType: 'image/svg+xml',
    body: STARTER_FAVICON_SVG,
  }));
  await page.route('**/favicon.ico', route => route.fulfill({
    status: 200,
    contentType: 'image/x-icon',
    body: STARTER_FAVICON_ICO,
  }));
  await page.route('**/icon-192.png', route => route.fulfill({
    status: 200,
    contentType: 'image/png',
    body: STARTER_ICON_192,
  }));
  await page.route('**/manifest.webmanifest', route => route.fulfill({
    status: 200,
    contentType: 'application/manifest+json',
    body: STARTER_MANIFEST,
  }));
}

async function bootPortal(page: Page) {
  await page.goto('/');
  await page.waitForFunction(() => (window as any).apiFetch !== undefined);
  await expect(page.locator('body')).toHaveClass(/portal-ready/);
}

test.describe('Consumer Portal Branding', () => {
  test('text-only app renders title without brand icon, link tags, or 404s', async ({ page }) => {
    const requestedUrls: string[] = [];
    const errorResponses: Array<{ url: string; status: number }> = [];

    page.on('request', req => {
      requestedUrls.push(new URL(req.url()).pathname);
    });
    page.on('response', res => {
      if (res.status() >= 400) {
        errorResponses.push({ url: new URL(res.url()).pathname, status: res.status() });
      }
    });

    await setupCoreRoutes(page, { name: 'Text Only App', version: '1.0.0' });
    await bootPortal(page);

    await expect(page.locator('#portal-title')).toHaveText('Text Only App');
    await expect(page.locator('#portal-title')).toBeVisible();

    const brandIcon = page.locator('#portal-brand-icon');
    await expect(brandIcon).toBeHidden();
    await expect(brandIcon).toHaveAttribute('hidden', '');
    expect(await brandIcon.getAttribute('src')).toBeNull();

    // No dynamic favicon / apple-touch-icon / manifest link tags injected
    const headLinkCount = await page.locator('head link[rel="icon"], head link[rel="apple-touch-icon"], head link[rel="manifest"]').count();
    expect(headLinkCount).toBe(0);

    // Zero asset requests or 4xx errors
    const brandingPaths = ['/favicon.svg', '/icon-192.png', '/icon-512.png', '/brand-icon.svg', '/manifest.webmanifest', '/manifest.json'];
    for (const p of brandingPaths) {
      expect(requestedUrls).not.toContain(p);
    }
    expect(errorResponses).toEqual([]);
  });

  test('branded app renders header icon in light & dark themes and injects head links without manifest.json', async ({ page }) => {
    await setupCoreRoutes(page, {
      name: 'Branded Device',
      version: '1.0.0',
      brand_icon: '/favicon.svg',
      favicon_svg: '/favicon.svg',
      favicon_ico: '/favicon.ico',
      apple_touch_icon: '/icon-192.png',
      manifest: '/manifest.webmanifest',
    });
    await setupStarterAssetRoutes(page);

    await page.setViewportSize({ width: 480, height: 800 });
    await bootPortal(page);

    const brandIcon = page.locator('#portal-brand-icon');
    const title = page.locator('#portal-title');

    await expect(title).toHaveText('Branded Device');
    await expect(brandIcon).toBeVisible();
    await expect(brandIcon).toHaveAttribute('src', '/favicon.svg');

    // Verify image actually decoded & matches 28x28 desktop sizing
    const iconMetrics = await brandIcon.evaluate((el: HTMLImageElement) => ({
      complete: el.complete,
      naturalWidth: el.naturalWidth,
      width: el.getBoundingClientRect().width,
      height: el.getBoundingClientRect().height,
    }));
    expect(iconMetrics.complete).toBe(true);
    expect(iconMetrics.naturalWidth).toBeGreaterThan(0);
    expect(iconMetrics.width).toBe(28);
    expect(iconMetrics.height).toBe(28);

    // Verify icon sits cleanly to the left of #portal-title without overlap
    const iconBox = await brandIcon.boundingBox();
    const titleBox = await title.boundingBox();
    expect(iconBox).not.toBeNull();
    expect(titleBox).not.toBeNull();
    expect(iconBox!.x + iconBox!.width).toBeLessThanOrEqual(titleBox!.x + 1);

    // Verify injected <head> link tags (ICO before SVG with sizes="any") and absence of /manifest.json
    const faviconIcoLink = page.locator('head link[data-portal-brand="favicon-ico"]');
    const faviconSvgLink = page.locator('head link[data-portal-brand="favicon-svg"]');
    await expect(faviconIcoLink).toHaveAttribute('href', '/favicon.ico');
    expect(await faviconIcoLink.getAttribute('sizes')).toBeNull();
    await expect(faviconSvgLink).toHaveAttribute('href', '/favicon.svg');
    await expect(faviconSvgLink).toHaveAttribute('type', 'image/svg+xml');
    await expect(faviconSvgLink).toHaveAttribute('sizes', 'any');
    const iconLinkOrder = await page.locator('head link[rel="icon"]').evaluateAll(
      links => links.map(link => link.getAttribute('data-portal-brand'))
    );
    expect(iconLinkOrder).toEqual(['favicon-ico', 'favicon-svg']);
    await expect(page.locator('head link[data-portal-brand="apple-touch-icon"]')).toHaveAttribute('href', '/icon-192.png');
    await expect(page.locator('head link[data-portal-brand="manifest"]')).toHaveAttribute('href', '/manifest.webmanifest');
    expect(await page.locator('head link[href="/manifest.json"]').count()).toBe(0);

    // Switch to dark theme and verify icon remains visible and unclipped
    await page.locator('.theme-btn[data-theme="dark"]').click();
    await expect(page.locator('html')).toHaveAttribute('data-theme', 'dark');
    await expect(brandIcon).toBeVisible();
    const darkNaturalWidth = await brandIcon.evaluate((el: HTMLImageElement) => el.naturalWidth);
    expect(darkNaturalWidth).toBeGreaterThan(0);
  });

  test('360px mobile viewport scales icon to 24px with zero horizontal overflow', async ({ page }) => {
    await setupCoreRoutes(page, {
      name: 'Mobile Branded App',
      version: '1.0.0',
      brand_icon: '/favicon.svg',
      favicon_svg: '/favicon.svg',
    });
    await setupStarterAssetRoutes(page);

    await page.setViewportSize({ width: 360, height: 740 });
    await bootPortal(page);

    const brandIcon = page.locator('#portal-brand-icon');
    await expect(brandIcon).toBeVisible();

    const layout = await page.evaluate(() => {
      const icon = document.getElementById('portal-brand-icon')!.getBoundingClientRect();
      const title = document.getElementById('portal-title')!.getBoundingClientRect();
      const toggle = document.getElementById('theme-toggle')!.getBoundingClientRect();
      return {
        iconWidth: icon.width,
        iconHeight: icon.height,
        iconRight: icon.right,
        titleLeft: title.left,
        titleRight: title.right,
        toggleLeft: toggle.left,
        scrollWidth: document.documentElement.scrollWidth,
        clientWidth: document.documentElement.clientWidth,
      };
    });

    expect(layout.iconWidth).toBe(24);
    expect(layout.iconHeight).toBe(24);
    expect(layout.iconRight).toBeLessThanOrEqual(layout.titleLeft + 1);
    expect(layout.titleRight).toBeLessThanOrEqual(layout.toggleLeft + 1);
    expect(layout.scrollWidth).toBeLessThanOrEqual(layout.clientWidth);
  });

  test('suppressed header icon hides #portal-brand-icon while retaining favicons', async ({ page }) => {
    await setupCoreRoutes(page, {
      name: 'Favicon Only App',
      version: '1.0.0',
      favicon_svg: '/favicon.svg',
      apple_touch_icon: '/icon-192.png',
    });
    await setupStarterAssetRoutes(page);

    await bootPortal(page);

    const brandIcon = page.locator('#portal-brand-icon');
    await expect(brandIcon).toBeHidden();
    expect(await brandIcon.getAttribute('src')).toBeNull();
    await expect(page.locator('head link[data-portal-brand="favicon-svg"]')).toHaveAttribute('href', '/favicon.svg');
    await expect(page.locator('head link[data-portal-brand="apple-touch-icon"]')).toHaveAttribute('href', '/icon-192.png');
  });

  test('broken brand_icon URL hides #portal-brand-icon via onerror fallback', async ({ page }) => {
    await setupCoreRoutes(page, {
      name: 'Broken Icon App',
      version: '1.0.0',
      brand_icon: '/missing-icon.svg',
    });
    await page.route('**/missing-icon.svg', route => route.fulfill({ status: 404, body: 'Not Found' }));

    await bootPortal(page);

    const brandIcon = page.locator('#portal-brand-icon');
    await expect(brandIcon).toBeHidden();
    await expect(brandIcon).toHaveAttribute('hidden', '');
    expect(await brandIcon.getAttribute('src')).toBeNull();
    await expect(page.locator('#portal-title')).toHaveText('Broken Icon App');
    await expect(page.locator('#portal-title')).toBeVisible();
  });
});
