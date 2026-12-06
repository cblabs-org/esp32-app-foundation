/*
 * ESP32 App Foundation (c) 2026 CB Labs
 *
 * https://github.com/cblabs-org/esp32-app-foundation
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Module: include/interfaces/IWebContributor.hpp
 * Description: Pure interface for kernel modules and optional modules that
 *              contribute REST API routes and navigation tabs to the
 *              WebServerManager. The web server calls registerRoutes() once
 *              during begin() and registerTabs() to collect navigation metadata.
 *
 *              Tab registration model:
 *              Modules override registerTabs(ITabRegistry&) to declare one or
 *              more UI tabs. Modules with no visible tab provide an empty
 *              override. Multi-tab modules register all their tabs in a single
 *              call, eliminating the need for inner stub objects.
 *
 * Exported Classes:
 * - IWebContributor: Abstract base for modules exposing REST endpoints
 *   - registerRoutes():  Register all routes with the provided PsychicHttpServer
 *   - registerTabs():    Register navigation tabs via ITabRegistry (pure virtual)
 *   - getApiPrefix():     Return the API path prefix for body-size middleware matching (or nullptr)
 *   - getMaxPostBody():   Return the max POST/PUT body size in bytes (default: 4096, ADR-15)
 *   - getUploadPath():    Return the exact route path for streaming binary uploads (or nullptr)
 *   - getMaxUploadSize(): Return the max streaming upload size in bytes (0 = server dynamic size)
 */

#pragma once

#include "interfaces/ITabRegistry.hpp"

// Forward-declare to avoid pulling in full headers in interface-only files.
// Concrete implementations include the full headers.
class PsychicHttpServer;
class AuthManager;

/**
 * @brief Contract for modules that expose REST API routes to the WebServerManager.
 *
 * Implementing modules call server.on() inside registerRoutes() to install
 * their handlers. The WebServerManager passes its PsychicHttpServer reference
 * during the begin() phase, before server.begin() is called.
 *
 * Tab registration:
 * Modules override registerTabs(ITabRegistry&) to declare their navigation tabs.
 * Modules that contribute only API routes (no visible tab) provide an empty
 * override. Multi-tab modules register all tabs in a single registerTabs() call.
 */
class IWebContributor {
public:
    /** @brief Destructor for IWebContributor. */
    virtual ~IWebContributor() = default;

    /**
     * @brief Register all REST API route handlers with the web server.
     *
     * Auth enforcement for /api/ paths is handled centrally by the global
     * auth middleware in WebServerManager. Individual route handlers do NOT
     * need to call checkPortalAuth() or use AUTH_PORTAL_GUARD.
     *
     * @param server Reference to the PsychicHttpServer instance.
     */
    virtual void registerRoutes(PsychicHttpServer& server) = 0;

    /**
     * @brief Register all navigation tabs this module contributes.
     *
     * Override to register one or more tabs via ITabRegistry::addTab().
     * Modules with no visible tab must provide an empty override.
     *
     * Top-level tab icons: When contributing top-level tabs with icons, provide
     * bare SVG inner geometry only (no outer <svg> tag and no inline stroke or
     * fill attributes). The web client wraps icons in a standard 24x24 Feather
     * SVG container with 2px stroke (stroke="currentColor" stroke-width="2").
     * Inline stroke attributes on inner elements silently override the wrapper
     * and break the design system. See ITabRegistry::addTab().
     *
     * @param registry  The ITabRegistry to register tabs with.
     */
    virtual void registerTabs(ITabRegistry& registry) = 0;

    /**
     * @brief Return the API path prefix for this contributor's routes.
     *
     * Used by the global body-size middleware to match incoming requests
     * to the correct body limit. Return nullptr if this contributor does
     * not register any POST/PUT routes (default).
     *
     * The prefix is matched using startsWith() — e.g. returning "/api/mcp"
     * matches "/api/mcp", "/api/mcp/config", etc.
     *
     * The returned string must have static storage duration (compile-time
     * string literal). Do not return String::c_str() or heap-allocated
     * memory — the pointer is stored for the process lifetime.
     *
     * @return API path prefix string (e.g. "/api/mcp"), or nullptr.
     */
    virtual const char* getApiPrefix() const { return nullptr; }

    /**
     * @brief Maximum POST/PUT body size this contributor's routes accept.
     *
     * The global body-size middleware in WebServerManager enforces this
     * limit for all routes matching this contributor's getApiPrefix().
     * Override to allow larger or smaller payloads than the ADR-15 default.
     *
     * @return Maximum body size in bytes. Default: 4096 (ADR-15).
     */
    virtual size_t getMaxPostBody() const { return 4096; }

    /**
     * @brief Return the exact route path for a streaming binary upload endpoint.
     *
     * Used by the global body-size middleware to exempt streaming multipart
     * upload endpoints (such as "/api/ota/upload") from the small JSON
     * getMaxPostBody() cap while keeping sibling JSON endpoints under the
     * contributor's getApiPrefix() capped at getMaxPostBody().
     *
     * The returned string must have static storage duration (compile-time
     * string literal) or nullptr if the contributor has no upload endpoint.
     *
     * @return Exact upload route path (e.g. "/api/ota/upload"), or nullptr.
     */
    virtual const char* getUploadPath() const { return nullptr; }

    /**
     * @brief Maximum streaming upload size this contributor accepts at getUploadPath().
     *
     * Returning 0 (default) defers to the WebServerManager's dynamically
     * computed partition-aware maxUploadSize.
     *
     * @return Maximum upload size in bytes, or 0 to use server dynamic size.
     */
    virtual size_t getMaxUploadSize() const { return 0; }
};
