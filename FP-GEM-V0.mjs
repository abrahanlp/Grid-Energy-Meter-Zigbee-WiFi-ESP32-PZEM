import * as m from 'zigbee-herdsman-converters/lib/modernExtend';

const every5s = (attribute) => ({
    attribute,
    minimumReportInterval: 5,
    maximumReportInterval: 20,
    reportableChange: 1,
});

export default {
    zigbeeModel: ['FP-GEM-V0'],
    model: 'FP-GEM-V0',
    vendor: 'FaultyProject',
    description: 'Grid energy meter with RGB LED',
    extend: [
        m.deviceEndpoints({
            endpoints: {reset: 1, led: 2},
            multiEndpointSkip: ['power', 'current', 'voltage', 'energy', 'ac_frequency', 'power_factor'],
        }),
        m.electricityMeter({acFrequency: true, powerFactor: true}),
        m.onOff({endpointNames: ['reset'], powerOnBehavior: false}),
        m.light({endpointNames: ['led'], color: {modes: ['xy']}}),
    ],
    configure: async (device) => {
        const endpoint = device.getEndpoint(1);

        await endpoint.configureReporting('haElectricalMeasurement', [
            every5s('rmsVoltage'),
            every5s('rmsCurrent'),
            every5s('activePower'),
            every5s('acFrequency'),
            every5s('powerFactor'),
        ]);

        await endpoint.configureReporting('seMetering', [
            {...every5s('currentSummDelivered'), maximumReportInterval: 60},
        ]);
    },
};
