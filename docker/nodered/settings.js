/**
 * Node-RED Settings — Polverine Air Quality System
 *
 * Based on the default Node-RED settings.js with the following changes:
 *   - credentialSecret set to false (credentials stored unencrypted)
 *     This is required because flows.json and flows_cred.json are
 *     bind-mounted from the host for version control.
 */

module.exports = {

    flowFile: 'flows.json',

    /** Disable credential encryption so bind-mounted flows_cred.json works
     *  without needing a runtime-generated key. */
    credentialSecret: false,

    flowFilePretty: true,

    uiPort: process.env.PORT || 1880,

    diagnostics: {
        enabled: true,
        ui: true,
    },

    runtimeState: {
        enabled: false,
        ui: false,
    },

    logging: {
        console: {
            level: "info",
            metrics: false,
            audit: false
        }
    },

    exportGlobalContextKeys: false,

    externalModules: {},

    editorTheme: {
        palette: {},
        projects: {
            enabled: false,
            workflow: {
                mode: "manual"
            }
        },
        codeEditor: {
            lib: "monaco",
            options: {}
        },
        markdownEditor: {
            mermaid: {
                enabled: true
            }
        },
        multiplayer: {
            enabled: false
        },
    },

    functionExternalModules: true,
    globalFunctionTimeout: 0,
    functionTimeout: 0,
    functionGlobalContext: {},

    debugMaxLength: 1000,
    mqttReconnectTime: 15000,
    serialReconnectTime: 15000,
}
