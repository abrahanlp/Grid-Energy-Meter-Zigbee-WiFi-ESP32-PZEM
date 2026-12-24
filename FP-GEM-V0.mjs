import * as m from 'zigbee-herdsman-converters/lib/modernExtend';

const reportConfig = (attribute) => ({
    attribute,
    minimumReportInterval: 5,
    maximumReportInterval: 60,
    reportableChange: 1,
});

const names = {
    voltage: 'Voltage',
    current: 'Current',
    power: 'Power',
    energy: 'Energy',
    ac_frequency: 'Frequency',
    power_factor: 'Cos(phi)',
};

const deviceClasses = {
    voltage: 'voltage',
    current: 'current',
    power: 'power',
    energy: 'energy',
    ac_frequency: 'frequency',
    power_factor: 'power_factor',
};

const meter = m.electricityMeter({
    acFrequency: true, 
    powerFactor: true}
);

for (const expose of meter.exposes) {
    console.log(JSON.stringify(expose, null, 2));

    if (names[expose.name]) {
        const homeAssistantOptions = {
            name: names[expose.name],
            enabledByDefault: true,
        };

        if (deviceClasses[expose.name]) {
            homeAssistantOptions.deviceClass = deviceClasses[expose.name];
        }

        expose.withHomeAssistant(homeAssistantOptions);

        if (expose.homeassistant) {
            delete expose.homeassistant.entityCategory;
            delete expose.homeassistant.entity_category;
        }
    }
}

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
        meter,
        m.onOff({endpointNames: ['reset'], powerOnBehavior: false}),
        m.light({endpointNames: ['led'], color: {modes: ['xy']}}),
    ],
    configure: async (device) => {
        const endpoint = device.getEndpoint(1);

        await endpoint.configureReporting('haElectricalMeasurement', [
            reportConfig('rmsVoltage'),
            reportConfig('rmsCurrent'),
            reportConfig('activePower'),
            reportConfig('acFrequency'),
            reportConfig('powerFactor'),
        ]);

        await endpoint.configureReporting('seMetering', [
            //{...reportConfig('currentSummDelivered'), maximumReportInterval: 60},
            reportConfig('currentSummDelivered'),
        ]);
    },
};
