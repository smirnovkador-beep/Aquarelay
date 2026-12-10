#!/usr/bin/env python3
"""Optional end-to-end check; run tools/simulate.py first. Requires Playwright Chromium."""
from pathlib import Path
import os
from playwright.sync_api import sync_playwright, expect

ROOT = Path(__file__).resolve().parents[1]
with sync_playwright() as p:
    launch = {"headless": True, "args": ["--no-sandbox"]}
    if os.environ.get("AQUARELAY_CHROMIUM"):
        launch["executable_path"] = os.environ["AQUARELAY_CHROMIUM"]
    browser = p.chromium.launch(**launch)
    page = browser.new_page(viewport={"width": 1440, "height": 1100}, device_scale_factor=1)
    errors = []
    page.on("pageerror", lambda error: errors.append(str(error)))
    page.goto("http://127.0.0.1:8080")
    expect(page.locator(".channel")).to_have_count(3)
    expect(page.locator("#modeBanner")).to_contain_text("СИМУЛЯЦИЯ")
    expect(page.locator("#start")).to_be_disabled()
    page.locator("#key").fill("preview-only")
    page.locator("#connect").click()
    expect(page.locator("#arm")).to_be_enabled()
    page.locator("#arm").click()
    expect(page.locator("#start")).to_be_enabled()
    page.locator("#start").click()
    expect(page.locator("#state")).to_have_text("Автоцикл")
    expect(page.locator(".running")).to_have_count(1)
    page.screenshot(path=str(ROOT / "docs/dashboard-preview.png"), full_page=True)
    page.locator("#stop").click()
    expect(page.locator("#state")).to_have_text("Стоп")
    expect(page.locator(".running")).to_have_count(0)
    expect(page.locator("#start")).to_be_disabled()
    page.locator("#reset").click()
    expect(page.locator("#state")).to_have_text("Ожидание")
    expect(page.locator("#start")).to_be_disabled()
    page.set_viewport_size({"width": 390, "height": 844})
    assert page.evaluate("document.documentElement.scrollWidth <= window.innerWidth")
    expect(page.locator("#stop")).to_be_visible()
    page.screenshot(path=str(ROOT / ".build/mobile-preview.png"), full_page=True)
    assert not errors, errors
    browser.close()
    print("Browser: access, start, animated virtual channel, stop latch, reset and mobile width passed")
