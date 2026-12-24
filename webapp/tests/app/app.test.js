import { afterEach, beforeEach, describe, expect, it, vi } from 'vitest';
import { flushPromises } from '@vue/test-utils';
import { mountSuspended, registerEndpoint } from '@nuxt/test-utils/runtime';
import App from '~/app.vue';
import { resetGlobalStore, useGlobalStore } from '~/composables/stores/useGlobalStore.js';

// Record the error dialogs instead of showing them
const messages = vi.hoisted(() => []);
vi.mock('@brumaombra/ui-vintage/message-dialog', () => ({
    showMessageDialog: options => {
        messages.push(options);
    }
}));

// Times the app read the settings of the device
let configCount;

// App of the test, unmounted afterwards
let wrapper;

// Open the app on a page, without the page itself (these tests are about what the app loads around it)
const openApp = async path => {
    wrapper = await mountSuspended(App, { route: path, global: { stubs: { NuxtLayout: true, NuxtPage: true } } });
    await flushPromises();
};

// App shell: it reads the settings of the device once, where they are needed
describe('app', () => {
    // Start with nothing read, on a device that answers
    beforeEach(() => {
        configCount = 0;
        messages.length = 0;
        resetGlobalStore();
        registerEndpoint('/api/config', () => {
            configCount += 1;
            return { errorId: null, errorMessage: null, data: { cryptoCoin: 'kaspa', matrixIntensity: 12 } };
        });
    });

    // Close the app between tests
    afterEach(() => wrapper.unmount());

    // The pages of the ticker need the settings
    it('reads the settings of the device on the ticker page', async () => {
        await openApp('/ticker');
        await vi.waitFor(() => expect(useGlobalStore().value.configLoaded).toBe(true));
        expect(configCount).toBe(1);
    });

    // Through the setup hotspot the device refuses everything but the Wi-Fi setup, so the first setup used to open with an error dialog
    it('does not read the settings on the setup page of the hotspot', async () => {
        for (const path of ['/ap-setup', '/ap-setup/', '/it/ap-setup']) {
            await openApp(path);
            expect(configCount, path).toBe(0);
            expect(messages, path).toHaveLength(0);
            wrapper.unmount();
        }
        await openApp('/ap-setup');
    });

    // Changing language on the setup page moves it to another address, which used to look like leaving it
    it('does not read the settings when the language changes on the setup page', async () => {
        await openApp('/ap-setup');
        await useNuxtApp().$i18n.setLocale('it');
        await vi.waitFor(() => expect(useRoute().path).toBe('/it/ap-setup'));
        await flushPromises();
        expect(configCount).toBe(0);

        // Go back to English for the other tests
        await useNuxtApp().$i18n.setLocale('en');
    });

    // Going from the setup page to the rest of the app still loads them
    it('reads the settings when leaving the setup page', async () => {
        await openApp('/ap-setup');
        expect(configCount).toBe(0);
        await useRouter().push('/ticker');
        await vi.waitFor(() => expect(useGlobalStore().value.configLoaded).toBe(true));
        expect(configCount).toBe(1);
    });
});