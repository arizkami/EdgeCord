// EdgeCord - Vanilla Discord Client for WebView2 + C++
// This file provides vanilla Discord functionality without mods or themes

// Configuration Management
class ConfigManager {
    constructor() {
        this.defaults = {
            windowStyle: "default",
            channel: "stable",
            bounceOnPing: false,
            edgecordCSP: true,
            minimizeToTray: true,
            overlayButtonColor: "#121214",
            keybinds: [],
            audio: {
                workaround: false,
                deviceSelect: true,
                granularSelect: true,
                ignoreVirtual: false,
                ignoreDevices: false,
                ignoreInputMedia: false,
                onlySpeakers: false,
                onlyDefaultSpeakers: true,
                loopbackType: "loopback"
            },
            multiInstance: false,
            mods: [],
            transparency: "none",
            spellcheck: true,
            hardwareAcceleration: true,
            performanceMode: "none",
            skipSplash: false,
            inviteWebsocket: true,
            startMinimized: false,
            disableHttpCache: false,
            disableAutogain: false,
            autoHideMenuBar: true,
            blockPowerSavingInVoiceChat: false,
            useMacSystemPicker: true,
            mobileMode: false,
            tray: "dynamic",
            doneSetup: false,
            popoutPiP: false,
            spellcheckLanguage: ["en-US"],
            sleepInBackground: false,
            noBundleUpdates: false,
            additionalArguments: "",
            customIcon: "",
            smoothScroll: true,
            autoScroll: false,
            useSystemCssEditor: false
        };
        this.config = { ...this.defaults };
        this.loadConfig();
    }

    loadConfig() {
        try {
            const stored = localStorage.getItem('edgecord-config');
            if (stored) {
                this.config = { ...this.defaults, ...JSON.parse(stored) };
            }
        } catch (error) {
            console.warn('Failed to load config, using defaults:', error);
        }
    }

    saveConfig() {
        try {
            localStorage.setItem('edgecord-config', JSON.stringify(this.config));
        } catch (error) {
            console.error('Failed to save config:', error);
        }
    }

    getConfig(key) {
        return this.config[key];
    }

    setConfig(key, value) {
        this.config[key] = value;
        this.saveConfig();
        // Notify C++ backend if needed
        if (window.chrome?.webview) {
            window.chrome.webview.postMessage({
                type: 'config-changed',
                key,
                value
            });
        }
    }
}

// Theme Management removed - vanilla Discord only

// Mod Management removed - vanilla Discord only

// WebView2 Bridge - replaces Electron's contextBridge
class WebViewBridge {
    constructor() {
        this.messageHandlers = new Map();
        this.setupMessageListener();
    }

    setupMessageListener() {
        if (window.chrome?.webview) {
            window.chrome.webview.addEventListener('message', (event) => {
                const { type, data, id } = event.data;
                const handler = this.messageHandlers.get(type);
                if (handler) {
                    const result = handler(data);
                    if (id) {
                        // Send response back
                        window.chrome.webview.postMessage({
                            type: 'response',
                            id,
                            result
                        });
                    }
                }
            });
        }
    }

    on(type, handler) {
        this.messageHandlers.set(type, handler);
    }

    send(type, data) {
        if (window.chrome?.webview) {
            window.chrome.webview.postMessage({ type, data });
        }
    }

    invoke(type, data) {
        return new Promise((resolve, reject) => {
            if (!window.chrome?.webview) {
                reject(new Error('WebView2 not available'));
                return;
            }

            const id = Math.random().toString(36).substr(2, 9);
            const timeout = setTimeout(() => {
                this.messageHandlers.delete(`response-${id}`);
                reject(new Error('Request timeout'));
            }, 5000);

            this.messageHandlers.set(`response-${id}`, (result) => {
                clearTimeout(timeout);
                this.messageHandlers.delete(`response-${id}`);
                resolve(result);
            });

            window.chrome.webview.postMessage({ type, data, id });
        });
    }
}

// Main EdgeCord Class
class EdgeCord {
    constructor() {
        this.configManager = new ConfigManager();
        this.bridge = new WebViewBridge();
        this.version = '0.1.0';
        this.platform = 'win32';
        
        this.setupEdgeCordAPI();
        this.setupDiscordPatches();
        this.init();
    }

    setupEdgeCordAPI() {
        // Create the edgecord global object for WebView2 bridge
        window.edgecord = {
            window: {
                show: () => this.bridge.send('window-show'),
                hide: () => this.bridge.send('window-hide'),
                minimize: () => this.bridge.send('window-minimize'),
                maximize: () => this.bridge.send('window-maximize'),
                unmaximize: () => this.bridge.send('window-unmaximize'),
                quit: () => this.bridge.send('window-quit'),
                maximized: () => this.bridge.invoke('window-is-maximized'),
                isNormal: () => this.bridge.invoke('window-is-normal'),
                startDrag: (x, y) => this.bridge.send('window-start-drag', { x, y }),
                restore: () => this.bridge.send('window-restore'),
                close: () => this.bridge.send('window-close'),
                isMaximized: () => this.bridge.invoke('window-is-maximized')
            },
            settings: {
                getConfig: () => this.configManager.config,
                setConfig: (key, value) => this.configManager.setConfig(key, value),
                openStorageFolder: () => this.bridge.send('open-storage-folder'),
                openThemesFolder: () => this.bridge.send('open-themes-folder'),
                openCustomIconDialog: () => this.bridge.send('open-custom-icon-dialog'),
                copyDebugInfo: () => this.bridge.send('copy-debug-info'),
                copyGPUInfo: () => this.bridge.send('copy-gpu-info'),
                setLang: (lang) => this.bridge.send('set-lang', lang),
                addKeybind: (keybind) => this.bridge.send('add-keybind', keybind),
                toggleKeybind: (id) => this.bridge.send('toggle-keybind', id),
                removeKeybind: (id) => this.bridge.send('remove-keybind', id)
            },
            // Theme management disabled in vanilla mode
            version: this.version,
            platform: this.platform,
            restart: () => this.bridge.send('restart'),
            electron: '99.0.0', // Fake Electron version
            getLang: (key) => this.bridge.invoke('get-lang', key),
            translations: '{}',
            // Additional properties referenced in index.js
            getVersion: () => this.version,
            flashFrame: (flag) => this.bridge.send('flash-frame', flag),
            setAlwaysOnTop: (flag) => this.bridge.send('set-always-on-top', flag),
            // Venmic support (disabled in vanilla mode)
            venmic: {
                isVenmicAvailable: () => false,
                start: () => Promise.resolve(null)
            }
        };
    }

    setupDiscordPatches() {
        // Hide the "Download Discord" nag
        window.localStorage.setItem("hideNag", "true");
        
        // Patch user agent to appear as Discord desktop app
        Object.defineProperty(navigator, 'userAgent', {
            get: () => 'Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) discord/1.0.9156 Chrome/124.0.6367.243 Electron/30.0.6 Safari/537.36',
            configurable: true
        });

        // Mock DiscordNative API
        window.DiscordNative = {
            app: {
                getVersion: () => '1.0.9156',
                getReleaseChannel: () => this.configManager.getConfig('channel') || 'stable',
                getBuildNumber: () => 999999,
                getModuleVersions: () => ({})
            },
            clipboard: {
                copy: (text) => navigator.clipboard.writeText(text),
                cut: () => {},
                paste: () => navigator.clipboard.readText(),
                read: () => navigator.clipboard.readText()
            },
            process: {
                platform: this.platform,
                arch: 'x64',
                env: {}
            },
            os: {
                platform: this.platform,
                release: '10.0.0',
                arch: 'x64'
            },
            window: {
                minimize: () => this.bridge.send('window-minimize'),
                maximize: () => this.bridge.send('window-maximize'),
                restore: () => this.bridge.send('window-restore'),
                close: () => this.bridge.send('window-close'),
                focus: () => this.bridge.send('window-focus'),
                blur: () => this.bridge.send('window-blur'),
                setAlwaysOnTop: (flag) => this.bridge.send('window-set-always-on-top', flag),
                isAlwaysOnTop: () => this.bridge.invoke('window-is-always-on-top'),
                flashFrame: (flag) => this.bridge.send('window-flash-frame', flag)
            }
        };

        // Mock process object
        if (!window.process) {
            window.process = {
                platform: this.platform,
                arch: 'x64',
                versions: {
                    electron: '30.0.6',
                    chrome: '124.0.6367.243',
                    node: '20.11.1'
                },
                env: {},
                argv: [],
                cwd: () => 'C:\\Users\\User\\AppData\\Local\\Discord',
                nextTick: (callback) => setTimeout(callback, 0)
            };
        }

        // Mock require function for basic modules
        if (!window.require) {
            window.require = (module) => {
                switch (module) {
                    case 'electron':
                        return {
                            ipcRenderer: {
                                send: (channel, ...args) => this.bridge.send(channel, args),
                                sendSync: (channel, ...args) => this.bridge.invoke(channel, args),
                                invoke: (channel, ...args) => this.bridge.invoke(channel, args),
                                on: (channel, listener) => this.bridge.on(channel, listener),
                                once: (channel, listener) => {
                                    const wrapper = (data) => {
                                        listener(null, data);
                                        this.bridge.messageHandlers.delete(channel);
                                    };
                                    this.bridge.on(channel, wrapper);
                                }
                            }
                        };
                    case 'path':
                        return {
                            join: (...paths) => paths.join('/'),
                            dirname: (path) => path.split('/').slice(0, -1).join('/'),
                            basename: (path) => path.split('/').pop()
                        };
                    default:
                        return {};
                }
            };
        }
    }

    async init() {
        // Setup Discord-specific patches
        this.setupDiscordSpecificPatches();
        
        console.log('EdgeCord initialized');
    }

    setupDiscordSpecificPatches() {
        // Patch notifications to focus window
        const originalNotification = window.Notification;
        window.Notification = class extends originalNotification {
            constructor(title, options) {
                super(title, options);
                this.addEventListener('click', () => {
                    window.edgecord.window.show();
                });
            }
        };

        // Patch window.open for popouts
        const originalOpen = window.open;
        window.open = function(url, name, features) {
            // Handle Discord popouts
            if (url && url.includes('discord.com')) {
                // Send to C++ backend to handle in new window
                window.edgecord.bridge?.send('open-popout', { url, name, features });
                return null;
            }
            return originalOpen.call(this, url, name, features);
        };

        // Add desktop app CSS classes
        document.documentElement.classList.add('desktop', 'edgecord');
        
        // Prevent web browser detection - only modify if chrome doesn't exist
        if (!window.chrome) {
            Object.defineProperty(window, 'chrome', {
                get: () => ({ webview: true }),
                configurable: true
            });
        } else {
            // If chrome already exists, just ensure webview property is available
            try {
                if (!window.chrome.webview) {
                    window.chrome.webview = true;
                }
            } catch (e) {
                // Ignore if we can't modify chrome object
                console.log('Could not modify chrome object:', e.message);
            }
        }
    }
}

// Initialize when DOM is ready
if (document.readyState === 'loading') {
    document.addEventListener('DOMContentLoaded', () => {
        new EdgeCord();
    });
} else {
    new EdgeCord();
}

// Export for potential external use
window.EdgeCord = EdgeCord;