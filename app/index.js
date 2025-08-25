// EdgeCord Discord Patch - Main injection script
// This script modifies Discord's web interface to integrate with EdgeCord
// Updated to reference edgecord-port.js

(function() {
    'use strict';

    // Wait for Discord to load
    function waitForDiscord() {
        if (typeof window.webpackChunkdiscord_app !== 'undefined') {
            initializeEdgeCord();
        } else {
            setTimeout(waitForDiscord, 100);
        }
    }

    function initializeEdgeCord() {
        console.log('[EdgeCord] Initializing Discord patches...');

        // Patch user agent to appear as Discord desktop client
        if (navigator.userAgent.includes('Electron')) {
            // Already appears as desktop client
        } else {
            // Spoof user agent for mobile mode compatibility
            Object.defineProperty(navigator, 'userAgent', {
                get: function() {
                    return 'Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) discord/1.0.9156 Chrome/124.0.6367.243 Electron/30.0.6 Safari/537.36';
                },
                configurable: true
            });
        }

        // Patch window.DiscordNative for compatibility
        if (!window.DiscordNative) {
            window.DiscordNative = {
                app: {
                    dock: {
                        setBadge: () => {},
                        bounce: () => {},
                    },
                    getBuildNumber: () => 999999,
                    getModuleVersions: () => ({}),
                    getVersion: () => '1.0.9156',
                    getReleaseChannel: () => 'stable',
                    isEmojiPanelSupported: () => true,
                    showEmojiPanel: () => {},
                    setUserDataPath: () => {},
                    relaunch: () => window.edgecord?.restart?.(),
                    getPath: (path) => {
                        const paths = {
                            userData: '%APPDATA%\\EdgeCord',
                            temp: '%TEMP%',
                            exe: 'EdgeCord.exe',
                            desktop: '%USERPROFILE%\\Desktop',
                            documents: '%USERPROFILE%\\Documents',
                            downloads: '%USERPROFILE%\\Downloads'
                        };
                        return paths[path] || '';
                    }
                },
                clipboard: {
                    copy: (text) => navigator.clipboard?.writeText?.(text),
                    copyImage: () => {},
                    read: () => navigator.clipboard?.readText?.() || Promise.resolve('')
                },
                ipc: {
                    on: () => {},
                    off: () => {},
                    send: () => {},
                    invoke: () => Promise.resolve()
                },
                isRenderer: true,
                nativeModules: {
                    canBootstrapNewUpdater: false,
                    ensureModule: () => Promise.resolve(),
                    requireModule: () => ({})
                },
                os: {
                    platform: 'win32',
                    release: '10.0.22631',
                    arch: 'x64'
                },
                powerMonitor: {
                    on: () => {},
                    removeAllListeners: () => {}
                },
                process: {
                    platform: 'win32',
                    arch: 'x64',
                    env: {}
                },
                remoteApp: {
                    dock: {
                        setBadge: () => {},
                        bounce: () => {}
                    },
                    getBuildNumber: () => 999999,
                    getVersion: () => '1.0.9156',
                    getReleaseChannel: () => 'stable'
                },
                remotePowerMonitor: {
                    on: () => {},
                    removeAllListeners: () => {}
                },
                safeStorage: {
                    encryptString: (str) => Buffer.from(str).toString('base64'),
                    decryptString: (encrypted) => Buffer.from(encrypted, 'base64').toString(),
                    isEncryptionAvailable: () => true
                },
                settings: {
                    get: () => undefined,
                    set: () => {},
                    getSync: () => undefined
                },
                userDataCache: {
                    getCached: () => undefined,
                    cacheUserData: () => {}
                },
                window: {
                    blur: () => window.edgecord?.hide?.(),
                    focus: () => window.edgecord?.show?.(),
                    flashFrame: (flag) => window.edgecord?.flashFrame?.(flag),
                    minimize: () => window.edgecord?.minimize?.(),
                    restore: () => window.edgecord?.show?.(),
                    setAlwaysOnTop: (flag) => window.edgecord?.setAlwaysOnTop?.(flag),
                    setProgressBar: () => {},
                    setZoomFactor: () => {}
                }
            };
        }

        // Patch notifications to focus window when clicked
        const originalNotification = window.Notification;
        if (originalNotification) {
            window.Notification = function(...args) {
                const notification = new originalNotification(...args);
                const originalOnClick = notification.onclick;
                notification.onclick = function(event) {
                    window.edgecord?.show?.();
                    if (originalOnClick) {
                        originalOnClick.call(this, event);
                    }
                };
                return notification;
            };
            Object.setPrototypeOf(window.Notification, originalNotification);
            Object.defineProperty(window.Notification, 'permission', {
                get: () => originalNotification.permission
            });
            Object.defineProperty(window.Notification, 'requestPermission', {
                value: originalNotification.requestPermission.bind(originalNotification)
            });
        }

        // Patch media devices for screen sharing
        if (navigator.mediaDevices && navigator.mediaDevices.getDisplayMedia) {
            const originalGetDisplayMedia = navigator.mediaDevices.getDisplayMedia;
            navigator.mediaDevices.getDisplayMedia = async function(constraints) {
                try {
                    const stream = await originalGetDisplayMedia.call(this, constraints);
                    
                    // Add virtual microphone if available
                    if (window.edgecord?.venmic?.isVenmicAvailable?.()) {
                        try {
                            const audioStream = await window.edgecord.venmic.start();
                            if (audioStream && audioStream.getAudioTracks().length > 0) {
                                const audioTrack = audioStream.getAudioTracks()[0];
                                stream.addTrack(audioTrack);
                            }
                        } catch (e) {
                            console.warn('[EdgeCord] Failed to add virtual microphone:', e);
                        }
                    }
                    
                    return stream;
                } catch (error) {
                    throw error;
                }
            };
        }

        // Hide Discord's "Download App" nag
        const style = document.createElement('style');
        style.textContent = `
            [class*="downloadApps"] { display: none !important; }
            [class*="downloadButton"] { display: none !important; }
            [class*="appDownloadButton"] { display: none !important; }
        `;
        document.head.appendChild(style);
        
        // Inject EdgeCord titlebar for window dragging (based on Legcord implementation)
        const titlebarHTML = `<nav class="edgecord-titlebar">
            <div class="window-title" id="edgecord-window-title"></div>
            <div class="winButtons_c38106 winButtonsWithDivider_c38106">
                <div class="winButton_c38106 winButtonMinMax_c38106" aria-label="Minimise" tabindex="-1" role="button" id="edgecord-minimize">
                    <svg aria-hidden="true" role="img" width="12" height="12" viewBox="0 0 12 12">
                        <rect fill="currentColor" width="10" height="1" x="1" y="6"></rect>
                    </svg>
                </div>
                <div class="winButton_c38106 winButtonMinMax_c38106" aria-label="Maximise" tabindex="-1" role="button" id="edgecord-maximize">
                    <svg aria-hidden="true" role="img" width="12" height="12" viewBox="0 0 12 12">
                        <rect width="9" height="9" x="1.5" y="1.5" fill="none" stroke="currentColor"></rect>
                    </svg>
                </div>
                <div class="winButton_c38106 winButtonClose_c38106 winButton_c38106" aria-label="Close" tabindex="-1" role="button" id="edgecord-quit">
                    <svg aria-hidden="true" role="img" width="12" height="12" viewBox="0 0 12 12">
                        <polygon fill="currentColor" fill-rule="evenodd" points="11 1.576 6.583 6 11 10.424 10.424 11 6 6.583 1.576 11 1 10.424 5.417 6 1 1.576 1.576 1 6 5.417 10.424 1"></polygon>
                    </svg>
                </div>
            </div>
        </nav>`;
        
        // Create and inject titlebar element
        const titlebarElement = document.createElement('div');
        titlebarElement.innerHTML = titlebarHTML;
        document.body.prepend(titlebarElement);
        
        // Add CSS for titlebar styling (without webkit-app-region since it doesn't work in WebView2)
        const titlebarCSS = `
            .edgecord-titlebar {
                position: fixed;
                top: 0;
                left: 0;
                right: 0;
                height: 32px;
                background: rgba(32, 34, 37, 0.95);
                backdrop-filter: blur(10px);
                z-index: 999999;
                pointer-events: auto;
                user-select: none;
                -webkit-user-select: none;
                display: flex;
                align-items: center;
                justify-content: space-between;
                cursor: move;
                border-bottom: 1px solid rgba(255, 255, 255, 0.1);
            }
            
            .edgecord-titlebar .window-title {
                flex: 1;
                text-align: center;
                color: var(--text-normal, #dcddde);
                font-size: 12px;
                font-weight: 500;
                pointer-events: none;
            }
            
            /* Use Discord's original window button styles */
            .winButtons_c38106 {
                display: flex;
                align-items: center;
                height: 100%;
            }
            
            .winButton_c38106 {
                width: 46px;
                height: 32px;
                border: none;
                background: transparent;
                color: #b9bbbe;
                display: flex;
                align-items: center;
                justify-content: center;
                cursor: pointer;
                transition: background-color 0.2s;
            }
            
            .winButton_c38106:hover {
                background-color: rgba(255, 255, 255, 0.1);
            }
            
            .winButtonClose_c38106:hover {
                background-color: #e81123 !important;
                color: white;
            }
            
            /* Adjust Discord's main container to account for titlebar */
            .container-2RRFHK {
                padding-top: 32px !important;
                top: -32px !important;
            }
            
            /* Hide Discord's native titlebar */
            [class*="titleBar"] {
                display: none !important;
            }
        `;
        
        const titlebarStyle = document.createElement('style');
        titlebarStyle.textContent = titlebarCSS;
        document.head.appendChild(titlebarStyle);
        
        // Add event listeners for window controls
        document.getElementById('edgecord-minimize').addEventListener('click', () => {
            window.edgecord.window.minimize();
        });
        
        document.getElementById('edgecord-maximize').addEventListener('click', () => {
            if (window.edgecord.window.isMaximized()) {
                window.edgecord.window.restore();
            } else {
                window.edgecord.window.maximize();
            }
        });
        
        document.getElementById('edgecord-quit').addEventListener('click', () => {
            window.edgecord.window.close();
        });
        
        // Add drag functionality to the custom titlebar
        const titlebar = document.querySelector('.edgecord-titlebar');
        if (titlebar) {
            titlebar.addEventListener('mousedown', (e) => {
                // Don't drag if clicking on window controls
                if (e.target.closest('#edgecord-window-controls')) {
                    return;
                }
                
                // Send drag start to C++ backend
                if (window.edgecord?.window?.startDrag) {
                    window.edgecord.window.startDrag(e.clientX, e.clientY);
                }
                
                e.preventDefault();
            });
            
            // Also add double-click to maximize/restore
            titlebar.addEventListener('dblclick', (e) => {
                // Don't trigger on window controls
                if (e.target.closest('#edgecord-window-controls')) {
                    return;
                }
                
                if (window.edgecord?.window) {
                    if (window.edgecord.window.isMaximized && window.edgecord.window.isMaximized()) {
                        if (window.edgecord.window.restore) window.edgecord.window.restore();
                    } else {
                        if (window.edgecord.window.maximize) window.edgecord.window.maximize();
                    }
                }
            });
        }

        // Set localStorage flag to hide nag
        localStorage.setItem('hideNag', 'true');

        // Inject EdgeCord version info
        const versionInfo = document.createElement('div');
        versionInfo.id = 'edgecord-version';
        versionInfo.style.cssText = `
            position: fixed;
            bottom: 10px;
            right: 10px;
            background: rgba(0, 0, 0, 0.8);
            color: white;
            padding: 5px 10px;
            border-radius: 5px;
            font-size: 12px;
            z-index: 9999;
            pointer-events: none;
            opacity: 0.7;
        `;
        versionInfo.textContent = `EdgeCord v${window.edgecord?.getVersion?.() || '1.0.0'}`;
        document.body.appendChild(versionInfo);

        // Auto-hide version info after 5 seconds
        setTimeout(() => {
            if (versionInfo.parentNode) {
                versionInfo.style.opacity = '0';
                setTimeout(() => {
                    if (versionInfo.parentNode) {
                        versionInfo.parentNode.removeChild(versionInfo);
                    }
                }, 1000);
            }
        }, 5000);

        console.log('[EdgeCord] Discord patches applied successfully');
    }

    // Start initialization
    if (document.readyState === 'loading') {
        document.addEventListener('DOMContentLoaded', waitForDiscord);
    } else {
        waitForDiscord();
    }
})();