import { afterEach, beforeEach, describe, expect, it, vi } from 'vitest';
import { readBody } from 'h3';
import { flushPromises } from '@vue/test-utils';
import { mountSuspended, registerEndpoint } from '@nuxt/test-utils/runtime';
import TickerPage from '~/pages/ticker.vue';
import DevicePage from '~/pages/device.vue';
import ApiKeyPage from '~/pages/api-key.vue';
import { loadDeviceConfig } from '~/composables/useDeviceConfig.js';
import { resetGlobalStore, useGlobalStore } from '~/composables/stores/useGlobalStore.js';

// Confirm every confirmation dialog right away (the tests check what is sent, not the dialog)
vi.mock('@brumaombra/ui-vintage/confirm-dialog', () => ({
    showConfirmDialog: ({ onConfirm }) => onConfirm()
}));

// Record the success and error dialogs instead of showing them
const messages = vi.hoisted(() => []);
vi.mock('@brumaombra/ui-vintage/message-dialog', () => ({
    showMessageDialog: options => {
        messages.push(options);
    }
}));

// Settings of the device, as GET /api/config answers them
const deviceConfig = {
    currentPrice: true,
    priceChange: false,
    marketCap: true,
    dailyHighLow: false,
    yearHighLow: false,
    openPrice: true,
    volume: false,
    cryptoCoin: 'kaspa',
    formatType: 'EU',
    matrixIntensity: 12,
    scrollSpeed: 4,
    matrixModules: 4,
    ssid: 'Home',
    apiKey: 'CG-***************xyz'
};

// Details of the device, as GET /api/device answers them (the device card of the gizmo-common layer reads them)
const deviceDetails = {
    name: 'Gizmo Ticker',
    version: 'v2026.11.04.1',
    uptimeSeconds: 93784,
    freeHeap: 187432,
    ssid: 'Home',
    accessPointActive: false,
    ip: '192.168.1.42',
    hostname: 'gizmo-ticker.local',
    signalQuality: 74
};

// The device API: whether the config answers, and the bodies of the saves
let isConfigAvailable;
let isDeviceAvailable;
let savedBodies;

// Answer like the device, or fail like a device that doesn't answer
const registerDeviceEndpoints = () => {
    registerEndpoint('/api/config', () => {
        if (!isConfigAvailable) throw createError({ statusCode: 500, data: { errorId: null, errorMessage: 'Unreachable', data: null } });
        return { errorId: null, errorMessage: null, data: deviceConfig };
    });
    registerEndpoint('/api/device', () => {
        if (!isDeviceAvailable) throw createError({ statusCode: 500, data: { errorId: null, errorMessage: 'Unreachable', data: null } });
        return { errorId: null, errorMessage: null, data: deviceDetails };
    });
    registerEndpoint('/api/settings', {
        method: 'POST',
        handler: async event => {
            savedBodies.push(await readBody(event));
            return { errorId: null, errorMessage: null, data: null };
        }
    });
    registerEndpoint('/api/api-key', {
        method: 'POST',
        handler: async event => {
            savedBodies.push(await readBody(event));
            return { errorId: null, errorMessage: null, data: null };
        }
    });
};

// Pages mounted by the test, unmounted afterwards (their pickers stay in the document otherwise)
const mountedWrappers = [];

// Mount a page that is unmounted after the test
const mountPage = async page => {
    const wrapper = await mountSuspended(page);
    mountedWrappers.push(wrapper);
    return wrapper;
};

// Find a button of a page by its text
const findButton = (wrapper, text) => wrapper.findAll('button').find(button => button.text().includes(text));

// Start each test with the store of a page that has not loaded the config yet
beforeEach(() => {
    isConfigAvailable = true;
    isDeviceAvailable = true;
    savedBodies = [];
    messages.length = 0;
    resetGizmoStore();
    resetGlobalStore();
    vi.spyOn(console, 'error').mockImplementation(() => {});
    registerDeviceEndpoints();
});

// Unmount the pages and close their dialogs between tests
afterEach(() => {
    while (mountedWrappers.length) mountedWrappers.pop().unmount();
    document.body.innerHTML = '';
});

// Loading the config: the ticker page may only save what the device sent
describe('loadDeviceConfig', () => {
    // A loaded config replaces the store defaults
    it('loads the settings of the device', async () => {
        await loadDeviceConfig();
        const globalStore = useGlobalStore();
        expect(globalStore.value.configLoaded).toBe(true);
        expect(globalStore.value.config.matrixIntensity).toBe(12);
        expect(globalStore.value.config.cryptoCoin).toBe('kaspa');
    });

    // A failed load is remembered, and the store keeps its defaults marked as not loaded
    it('remembers a failed load', async () => {
        isConfigAvailable = false;
        await expect(loadDeviceConfig()).rejects.toThrow();
        const globalStore = useGlobalStore();
        expect(globalStore.value.configLoaded).toBe(false);
        expect(globalStore.value.configLoadFailed).toBe(true);
    });
});

// Ticker page: never a form full of defaults that could be saved over the real settings
describe('ticker page', () => {
    // A failed Wi-Fi scan used to skip the config load, and Save then sent everything hidden and intensity 0 to the device
    it('offers to try again instead of the form when the config failed to load', async () => {
        // Fail the load
        isConfigAvailable = false;
        await loadDeviceConfig().catch(() => {});

        // Expect the retry, and no way to save
        const wrapper = await mountSuspended(TickerPage);
        expect(wrapper.text()).toContain('Couldn\'t read the settings');
        expect(wrapper.find('form').exists()).toBe(false);
        expect(wrapper.findAll('button').some(button => button.text().includes('Save settings'))).toBe(false);
    });

    // Trying again once the device answers shows the real settings
    it('shows the real settings after trying again', async () => {
        // Fail the first load, then let the device answer
        isConfigAvailable = false;
        await loadDeviceConfig().catch(() => {});
        const wrapper = await mountSuspended(TickerPage);
        isConfigAvailable = true;

        // Try again
        await wrapper.findAll('button').find(button => button.text().includes('Try again')).trigger('click');

        // Expect the form with the values of the device
        await vi.waitFor(() => expect(wrapper.find('form').exists()).toBe(true));
        expect(wrapper.text()).toContain('80%'); // Intensity 12 of 15
    });

    // While the config is still loading, there is no form either
    it('waits for the config before showing the form', async () => {
        const wrapper = await mountSuspended(TickerPage);
        expect(wrapper.find('form').exists()).toBe(false);
    });

    // The sliders are rows of the matrix group, with their value on the first line
    it('shows the matrix sliders as rows of a titled group', async () => {
        await loadDeviceConfig();
        const wrapper = await mountSuspended(TickerPage);
        const group = wrapper.findAll('section').find(section => section.find('h2').text() === 'Matrix');
        expect(group.findAll('[role="slider"]')).toHaveLength(2);
        expect(group.text()).toContain('Matrix intensity');
        expect(group.text()).toContain('80%');
    });

    // Saving sends the settings read from the device
    it('saves the settings of the device', async () => {
        // Load the config and save it as is
        await loadDeviceConfig();
        const wrapper = await mountSuspended(TickerPage);
        await wrapper.find('form').trigger('submit');

        // Expect the real values in the saved body
        await vi.waitFor(() => expect(savedBodies).toHaveLength(1));
        expect(savedBodies[0]).toMatchObject({ currentPrice: true, marketCap: true, matrixIntensity: 12, scrollSpeed: 4, formatType: 'EU' });
    });

    // Changing tab between picking the modules and saving used to lose the number the device runs with, so the save didn't say that the ticker restarts
    it('says that the ticker restarts after changing tab before the save', async () => {
        // Pick 12 modules
        await loadDeviceConfig();
        const wrapper = await mountPage(TickerPage);
        await findButton(wrapper, 'Modules').trigger('click');
        await vi.waitFor(() => expect(document.body.textContent).toContain('12 modules'));
        [...document.body.querySelectorAll('button')].find(button => button.textContent.includes('12 modules')).click();
        await flushPromises();

        // Leave the page, come back and save
        mountedWrappers.pop().unmount();
        const reopenedPage = await mountPage(TickerPage);
        await reopenedPage.find('form').trigger('submit');
        await vi.waitFor(() => expect(messages).toHaveLength(1));
        expect(savedBodies[0].matrixModules).toBe(12);
        expect(messages[0].message).toContain('restarting to use 12 modules');

        // Saving again changes nothing on the device, so it doesn't restart
        await reopenedPage.find('form').trigger('submit');
        await vi.waitFor(() => expect(messages).toHaveLength(2));
        expect(messages[1].message).toContain('saved successfully');
    });

    // The device card lives on the device page, like in every OpenGizmo app
    it('has no device card', async () => {
        await loadDeviceConfig();
        const wrapper = await mountSuspended(TickerPage);
        await vi.waitFor(() => expect(wrapper.find('form').exists()).toBe(true));
        expect(findButton(wrapper, 'Restart')).toBeUndefined();
    });
});

// Device page: the device card of the layer, with the ticker's reset of the saved settings
describe('device page', () => {
    // The device rows come from the card of the gizmo-common layer, which reads GET /api/device
    it('shows the device card with the details of the device', async () => {
        await loadDeviceConfig();
        const wrapper = await mountSuspended(DevicePage);
        await vi.waitFor(() => expect(wrapper.text()).toContain('v2026.11.04.1'));
        expect(wrapper.text()).toContain('1d 2h 3m');
        expect(wrapper.text()).toContain('192.168.1.42');
        expect(findButton(wrapper, 'Restart')).toBeDefined();
        expect(findButton(wrapper, 'Forget network')).toBeDefined();
    });

    // Restarting is most needed when the settings can't be read, so the card doesn't wait for them
    it('shows the device card even when the settings cannot be read', async () => {
        isConfigAvailable = false;
        await loadDeviceConfig().catch(() => {});
        const wrapper = await mountSuspended(DevicePage);
        await vi.waitFor(() => expect(findButton(wrapper, 'Restart')).toBeDefined());
        expect(wrapper.text()).not.toContain('Reset saved settings'); // It needs the settings
    });

    // The reset of the settings is the ticker's own action, in the last group with the other destructive ones of the card
    it('keeps the reset of the saved settings', async () => {
        await loadDeviceConfig();
        const wrapper = await mountSuspended(DevicePage);
        await vi.waitFor(() => expect(wrapper.text()).toContain('Reset saved settings'));

        // Expect the group of actions to end with the two destructive rows
        const group = wrapper.findAll('section').find(section => section.find('h2').text() === 'Actions');
        expect(group.findAll('li').map(row => row.text())).toEqual(['Restart', 'Forget network', 'Reset saved settings']);
    });

    // The reset must stay reachable when the device details can't be read (it only needs the settings)
    it('keeps the reset of the saved settings when the device details cannot be read', async () => {
        isDeviceAvailable = false;
        await loadDeviceConfig();
        const wrapper = await mountSuspended(DevicePage);
        await vi.waitFor(() => expect(wrapper.text()).toContain('Try again'));
        expect(wrapper.text()).toContain('Reset saved settings');
    });

    // The reset takes the Wi-Fi and the API key too, and the dialog used to say only that the settings were cleared (in the English of the firmware, in every language)
    it('says what the reset takes away, and forgets the old settings', async () => {
        // Reset a device whose settings are loaded
        registerEndpoint('/api/reset-settings', { method: 'POST', handler: () => ({ errorId: null, errorMessage: null, data: { message: 'Settings cleared. Restarting...' } }) });
        await loadDeviceConfig();
        const wrapper = await mountPage(DevicePage);
        await vi.waitFor(() => expect(wrapper.text()).toContain('Reset saved settings'));
        await findButton(wrapper, 'Reset saved settings').trigger('click');

        // Expect the dialog to name the Wi-Fi and the hotspot
        await vi.waitFor(() => expect(messages).toHaveLength(1));
        expect(messages[0].message).toContain('API key and the Wi-Fi network');
        expect(messages[0].message).toContain('Gizmo-Ticker');

        // Expect nothing left of the old settings: saving them again used to undo the reset
        const globalStore = useGlobalStore();
        expect(globalStore.value.configLoaded).toBe(false);
        expect(globalStore.value.config.apiKey).toBe('');
        expect(wrapper.text()).toContain('Couldn\'t read the device');
        const tickerPage = await mountPage(TickerPage);
        expect(tickerPage.find('form').exists()).toBe(false);
        expect(tickerPage.text()).toContain('Try again');
    });

    // The settings form is on the ticker page
    it('has no settings form', async () => {
        await loadDeviceConfig();
        const wrapper = await mountSuspended(DevicePage);
        await vi.waitFor(() => expect(wrapper.text()).toContain('Reset saved settings'));
        expect(wrapper.find('form').exists()).toBe(false);
    });
});

// API key page: the key the device stores is the one CoinGecko accepts
describe('api key page', () => {
    // Type a key in the field and submit the form
    const submitApiKey = async (wrapper, apiKey) => {
        await wrapper.find('#apiKey').setValue(apiKey);
        await wrapper.find('form').trigger('submit');
        await flushPromises();
    };

    // A pasted key used to keep its spaces and line breaks, and CoinGecko refused it forever
    it('saves the key without the spaces around it', async () => {
        const wrapper = await mountSuspended(ApiKeyPage);
        await submitApiKey(wrapper, '  CG-pasted-key-123 \n');

        // Expect the trimmed key to be sent, then shown masked once the device answered
        await vi.waitFor(() => expect(savedBodies).toEqual([{ apiKey: 'CG-pasted-key-123' }]));
        await vi.waitFor(() => expect(wrapper.text()).toContain('CG-***********123'));
    });

    // The page used to say "No key saved yet" whenever the settings weren't there, although the device had a key
    it('says "no key" only when the device said so', async () => {
        // Still reading the settings
        const wrapper = await mountPage(ApiKeyPage);
        expect(wrapper.text()).toContain('Syncing device');

        // The settings can't be read
        isConfigAvailable = false;
        await loadDeviceConfig().catch(() => {});
        await flushPromises();
        expect(wrapper.text()).toContain('Couldn\'t read the saved key');
        expect(wrapper.text()).not.toContain('No key saved yet');

        // The device has no key
        registerEndpoint('/api/config', () => ({ errorId: null, errorMessage: null, data: { ...deviceConfig, apiKey: '' } }));
        await loadDeviceConfig();
        await flushPromises();
        expect(wrapper.text()).toContain('No key saved yet');
    });

    // A key of only spaces is not a key
    it('refuses a key made of spaces', async () => {
        const wrapper = await mountSuspended(ApiKeyPage);
        await submitApiKey(wrapper, '    ');
        expect(savedBodies).toEqual([]);
    });

    // The field stops at the 34 characters the device stores
    it('limits the key to what the device stores', async () => {
        const wrapper = await mountSuspended(ApiKeyPage);
        expect(wrapper.find('#apiKey').attributes('maxlength')).toBe('34');
    });

    // After a failed save, the typed key stays in the field to try again
    it('keeps the key in the field when the save fails', async () => {
        // Make the save fail
        registerEndpoint('/api/api-key', {
            method: 'POST',
            handler: () => {
                throw createError({ statusCode: 500, data: { errorId: 'api_key_save_failed', errorMessage: 'Failed', data: null } });
            }
        });

        // Expect the key to still be there
        const wrapper = await mountSuspended(ApiKeyPage);
        await submitApiKey(wrapper, 'CG-key-to-keep');

        // Wait for the failure to be handled, then expect the key to still be there
        await vi.waitFor(() => expect(console.error).toHaveBeenCalled());
        expect(wrapper.find('#apiKey').element.value).toBe('CG-key-to-keep');
    });
});