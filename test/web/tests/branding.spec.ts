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

  test('custom --primary propagates through portal components, splash spinner is neutral, and screenshot.html is branded', async ({ page }) => {
    const customCss = ':root { --primary: #f57c00; }';
    const customTabs = [
      { name: 'WiFi',     id: 'wifi',     parent: null,      order: 0 },
      { name: 'Display',  id: 'display',  parent: null,      order: 30, script: 'display.js' },
      { name: 'Settings', id: 'settings', parent: 'Display', order: 10 },
      { name: 'Carousel', id: 'carousel', parent: 'Display', order: 20, script: 'carousel.js' },
      { name: 'System',   id: 'system',   parent: null,      order: 100 },
      { name: 'Status',   id: 'system',   parent: 'System',  order: 0 },
      { name: 'MCP',      id: 'mcp',      parent: 'System',  order: 2, script: 'mcp.js' },
    ];

    await setupCoreRoutes(page, {
      name: 'Orange Brand App',
      version: '1.0.0',
      stylesheet: '/consumer-theme.css',
      favicon_svg: '/favicon.svg',
      favicon_ico: '/favicon.ico',
      apple_touch_icon: '/icon-192.png',
    });
    await setupStarterAssetRoutes(page);
    await page.route('**/consumer-theme.css', route => route.fulfill({
      status: 200,
      contentType: 'text/css',
      body: customCss,
    }));
    await page.route('**/api/tabs', route => route.fulfill({ json: customTabs }));
    await page.route('**/api/wifi/scan', route => route.fulfill({
      json: { networks: [{ ssid: 'OrangeNet', rssi: -45, secure: true }] },
    }));
    await page.route('**/api/display/status', route => route.fulfill({
      json: { brightness: 200, flip: false, screensaverEnabled: true, rotationInterval: 10, autoRotate: true },
    }));
    await page.route('**/api/display/boards', route => route.fulfill({
      json: { boards: [{ index: 0, name: 'Clock', isActive: true }, { index: 1, name: 'Weather', isActive: false }] },
    }));
    await page.route('**/api/mcp/status', route => route.fulfill({ json: { initialized: true, toolCount: 1 } }));
    await page.route('**/api/mcp/config', route => route.fulfill({ json: { enabled: true, readOnly: false } }));
    await page.route('**/api/mcp', route => route.fulfill({ json: { jsonrpc: '2.0', id: 1, result: { tools: [] } } }));

    // Intercept index.html to verify neutral splash spinner CSS before portal-ready removes it
    await page.goto('/');
    await page.waitForFunction(() => (window as any).apiFetch !== undefined);
    await expect(page.locator('body')).toHaveClass(/portal-ready/);

    const parseRgb = async (raw: string) => page.evaluate((colorStr: string) => {
      const mRgb = colorStr.match(/rgba?\(\s*([\d.]+),\s*([\d.]+),\s*([\d.]+)(?:,\s*([\d.]+))?\s*\)/);
      if (mRgb) return { r: Number(mRgb[1]), g: Number(mRgb[2]), b: Number(mRgb[3]), a: mRgb[4] === undefined ? 1 : Number(mRgb[4]) };
      const mSrgb = colorStr.match(/color\(srgb\s+([\d.]+)\s+([\d.]+)\s+([\d.]+)(?:\s*\/\s*([\d.]+))?\s*\)/);
      if (mSrgb) return { r: Math.round(Number(mSrgb[1]) * 255), g: Math.round(Number(mSrgb[2]) * 255), b: Math.round(Number(mSrgb[3]) * 255), a: mSrgb[4] === undefined ? 1 : Number(mSrgb[4]) };
      return null;
    }, raw);

    // Derived tokens should track #f57c00 (r=245, g=124, b=0) rather than blue #2196F3
    const tokens = await page.evaluate(() => {
      const probe = document.createElement('div');
      probe.style.backgroundColor = 'var(--primary-alpha)';
      probe.style.color = 'var(--primary-hover)';
      document.body.appendChild(probe);
      const cs = getComputedStyle(probe);
      const result = { bg: cs.backgroundColor, hover: cs.color };
      probe.remove();
      return result;
    });
    const alphaRgb = await parseRgb(tokens.bg);
    const hoverRgb = await parseRgb(tokens.hover);
    expect(alphaRgb).not.toBeNull();
    expect(alphaRgb!.r).toBeGreaterThan(200);
    expect(alphaRgb!.b).toBeLessThan(30);
    expect(alphaRgb!.a).toBeCloseTo(0.1, 2);
    expect(hoverRgb).not.toBeNull();
    expect(hoverRgb!.r).toBeGreaterThan(180);
    expect(hoverRgb!.b).toBeLessThan(30);

    // Inline splash spinner rule must use neutral currentColor, never #2196F3
    const splashCssText = await page.evaluate(() => {
      for (const sheet of Array.from(document.styleSheets)) {
        try {
          for (const rule of Array.from(sheet.cssRules)) {
            if (rule instanceof CSSStyleRule && rule.selectorText === '.splash-spinner') {
              return rule.cssText;
            }
          }
        } catch {
          // ignore cross-origin stylesheets
        }
      }
      return '';
    });
    expect(splashCssText).toContain('currentcolor');
    expect(splashCssText.toLowerCase()).not.toContain('2196f3');
    expect(splashCssText).not.toContain('33, 150, 243');

    // WiFi selected row background uses var(--primary-alpha)
    await page.locator('#nav-wifi').click();
    await page.locator('#wifi-scan-btn').click();
    const wifiRow = page.locator('.wifi-net-item[data-ssid="OrangeNet"]');
    await expect(wifiRow).toBeVisible();
    await wifiRow.click();
    await wifiRow.evaluate(el => Promise.all(el.getAnimations().map(a => a.finished)));
    const wifiBg = await wifiRow.evaluate(el => getComputedStyle(el).backgroundColor);
    const wifiRgb = await parseRgb(wifiBg);
    expect(wifiRgb).not.toBeNull();
    expect(wifiRgb!.r).toBeGreaterThan(200);
    expect(wifiRgb!.b).toBeLessThan(30);

    // MCP protocol info card uses var(--primary-alpha)
    await page.locator('#nav-system').click();
    await page.locator('#pill-mcp').click();
    const mcpCard = page.locator('#tab-mcp article').filter({ hasText: 'MCP Protocol Info' });
    await expect(mcpCard).toBeVisible();
    const mcpStyles = await mcpCard.evaluate(el => ({
      bg: getComputedStyle(el).backgroundColor,
      border: getComputedStyle(el).borderColor,
    }));
    const mcpBgRgb = await parseRgb(mcpStyles.bg);
    expect(mcpBgRgb).not.toBeNull();
    expect(mcpBgRgb!.r).toBeGreaterThan(200);
    expect(mcpBgRgb!.b).toBeLessThan(30);
    expect(mcpStyles.border).toBe('rgb(245, 124, 0)');

    // Carousel active board row uses var(--primary-alpha)
    await page.locator('#nav-display').click();
    await page.locator('#pill-carousel').click();
    const activeBoardRow = page.locator('#carousel-boards-list > div').first();
    await expect(activeBoardRow).toBeVisible();
    const carouselBg = await activeBoardRow.evaluate(el => getComputedStyle(el).backgroundColor);
    const carouselRgb = await parseRgb(carouselBg);
    expect(carouselRgb).not.toBeNull();
    expect(carouselRgb!.r).toBeGreaterThan(200);
    expect(carouselRgb!.b).toBeLessThan(30);

    // #display-font-group checked label uses var(--primary-alpha)
    await page.evaluate(() => {
      const grp = document.createElement('div');
      grp.id = 'display-font-group';
      grp.innerHTML = '<label><input type="radio" name="font-test" checked>Default</label>';
      document.body.appendChild(grp);
    });
    const fontLabelBg = await page.locator('#display-font-group label').evaluate(el => getComputedStyle(el).backgroundColor);
    const fontRgb = await parseRgb(fontLabelBg);
    expect(fontRgb).not.toBeNull();
    expect(fontRgb!.r).toBeGreaterThan(200);
    expect(fontRgb!.b).toBeLessThan(30);
    await page.evaluate(() => document.getElementById('display-font-group')?.remove());

    // screenshot.html fetches /api/app, updates title, injects stylesheet & favicons
    await page.goto('/screenshot.html');
    await expect(page).toHaveTitle(/Orange Brand App/);
    await expect(page.locator('head link[rel="stylesheet"][href="/consumer-theme.css"]')).toHaveCount(1);
    await expect(page.locator('head link[data-portal-brand="favicon-svg"]')).toHaveAttribute('href', '/favicon.svg');
    await expect(page.locator('head link[data-portal-brand="favicon-ico"]')).toHaveAttribute('href', '/favicon.ico');
    await expect(page.locator('head link[data-portal-brand="apple-touch-icon"]')).toHaveAttribute('href', '/icon-192.png');
    const screenshotPrimary = await page.evaluate(() =>
      getComputedStyle(document.documentElement).getPropertyValue('--primary').trim()
    );
    expect(screenshotPrimary.toLowerCase()).toBe('#f57c00');
  });

  test('credits modal uses --border dividers and .dialog-close-btn class', async ({ page }) => {
    await setupCoreRoutes(page, { name: 'Credits Test App', version: '1.0.0' });
    await bootPortal(page);

    await page.locator('#credits-btn').click();
    const dialog = page.locator('#credits-dialog');
    await expect(dialog).toBeVisible();

    const closeBtn = page.locator('#credits-close');
    await expect(closeBtn).toHaveClass(/dialog-close-btn/);
    expect(await closeBtn.getAttribute('style')).toBeNull();

    // Light mode: --border is #dee2e6 -> rgb(222, 226, 230)
    const lightBorders = await page.evaluate(() => {
      const card = document.querySelector('#tab-credits .card')!;
      const rows = card.querySelectorAll(':scope > div');
      return {
        row: getComputedStyle(rows[0]).borderBottomColor,
        footer: getComputedStyle(rows[rows.length - 1]).borderTopColor,
      };
    });
    expect(lightBorders.row).toBe('rgb(222, 226, 230)');
    expect(lightBorders.footer).toBe('rgb(222, 226, 230)');

    // Dark mode: close modal to toggle theme, re-open, verify --border is #333333 -> rgb(51, 51, 51)
    await closeBtn.click();
    await expect(dialog).toBeHidden();
    await page.locator('.theme-btn[data-theme="dark"]').click();
    await page.locator('#credits-btn').click();
    await expect(dialog).toBeVisible();
    const darkBorders = await page.evaluate(() => {
      const card = document.querySelector('#tab-credits .card')!;
      const rows = card.querySelectorAll(':scope > div');
      return {
        row: getComputedStyle(rows[0]).borderBottomColor,
        footer: getComputedStyle(rows[rows.length - 1]).borderTopColor,
      };
    });
    expect(darkBorders.row).toBe('rgb(51, 51, 51)');
    expect(darkBorders.footer).toBe('rgb(51, 51, 51)');
  });
});
