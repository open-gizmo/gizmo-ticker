import { EspMockError, createSuccessResponse, handleEspMockError, readMockJsonBody } from 'gizmo-common/web/server/utils/gizmo-mock.js';
import { getEspMockState, isValidApiKey } from '~~/server/utils/esp-mock-state.js';

export default defineEventHandler(async event => {
    try {
        // Get the request body
        const body = await readMockJsonBody(event);
        const apiKey = body.apiKey;

        // Validate the API key like the firmware (an empty key is accepted and clears it)
        if (apiKey == null) {
            throw new EspMockError(400, 'missing_api_key', 'Missing apiKey field');
        }

        if (typeof apiKey !== 'string') {
            throw new EspMockError(400, 'invalid_api_key', 'Invalid apiKey field');
        }

        if (!isValidApiKey(apiKey)) {
            throw new EspMockError(400, 'invalid_api_key', 'apiKey is too long or has invalid characters');
        }

        // Persist the API key in mock state
        getEspMockState().config.apiKey = apiKey;

        // Return the firmware success shape
        return createSuccessResponse();
    } catch (error) {
        return handleEspMockError({ event, error, errorId: 'api_key_save_failed', errorMessage: 'Failed to save the API key' });
    }
});
