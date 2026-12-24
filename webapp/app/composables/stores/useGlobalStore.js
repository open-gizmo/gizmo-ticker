// Initial state object (a factory, so every reset gets a fresh copy)
const initialState = () => ({
    // Cached full device config payload
    config: {
        currentPrice: false,
        priceChange: false,
        marketCap: false,
        dailyHighLow: false,
        yearHighLow: false,
        openPrice: false,
        volume: false,
        cryptoCoin: 'bitcoin',
        formatType: 'US',
        matrixIntensity: 0,
        scrollSpeed: 0,
        matrixModules: 4,
        apiKey: ''
    },

    // Number of matrix modules the device runs with now (the one last read or saved), to tell when a save restarts it
    savedMatrixModules: null,

    // Flag to track whether the config payload has been fetched at least once
    configLoaded: false,

    // Flag set when the config couldn't be fetched (the ticker page then offers to try again)
    configLoadFailed: false
});

// Shared device and UI state for the webapp
export const useGlobalStore = () => useState('global', initialState);

// Reset the shared state
export const resetGlobalStore = () => {
    const globalStore = useGlobalStore();
    globalStore.value = initialState();
};