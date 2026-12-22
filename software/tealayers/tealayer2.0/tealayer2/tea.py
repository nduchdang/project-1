
# Contains the Code for Tea Layer for use in TeaLarning and TensorFlow 2.0

# Future Imports:
from __future__ import absolute_import, division, print_function

# General Imports:
import tensorflow as tf
import numpy as np

# From Imports:
from tensorflow.keras import layers, activations, initializers, regularizers, constraints


# Custom Round Gradient:
# Forward pass: round values normally.
# Backward pass: use identity gradient (Straight-Through Estimator).
@tf.custom_gradient
def _round_with_identity_gradient(x):
    y = tf.round(x)

    def grad(dy):
        return dy

    return y, grad


######################################################################################################################################
class Tea(layers.Layer):
    """
    The following is an implementation of a TeaLayer used to implement IBM's TeaLarning Training
    method for RANC-based TrueNorth deployment.

    Each layer contains statically initialized weights, multiplied by trainable connections.

    During feed-forward:
        - Connections are rounded.
        - Connections are clipped to [0, 1].
        - Inputs are rounded to binary spikes.
        - Weighted connections are calculated using static weights.
        - Biases are rounded.
        - Outputs use a threshold >= 0 during inference.

    During training, sigmoid activation estimates spiking behavior.
    """

    def __init__(self,
                 units,
                 activation='sigmoid',
                 use_bias=True,
                 weight_initializer=None,
                 bias_initializer='zeros',
                 connection_initializer=None,
                 connection_regularizer=None,
                 connection_constraint=None,
                 round_input=True,
                 round_connections=True,
                 clip_connections=True,
                 round_bias=True,
                 constrain_after_train=True,
                 **kwargs):

        super(Tea, self).__init__(**kwargs)

        self.units = units

        self.activation = activations.get(activation)

        self.use_bias = use_bias

        if connection_initializer:
            self.connection_initializer = connection_initializer
        else:
            self.connection_initializer = initializers.TruncatedNormal(mean=0.5)

        if weight_initializer:
            self.weight_initializer = weight_initializer
        else:
            self.weight_initializer = tea_weight_initializer

        self.bias_initializer = bias_initializer

        self.connection_regularizer = connection_regularizer

        self.connection_constraint = connection_constraint

        self.input_width = None

        self.round_input = round_input

        self.round_connections = round_connections

        self.clip_connections = clip_connections

        self.round_bias = round_bias

        self.constrain_after_train = constrain_after_train

        self.uses_learning_phase = True

    ##################################################################################################################################
    def build(self, input_shape):
        assert len(input_shape) >= 2

        super(Tea, self).build(input_shape)

        shape = (input_shape[-1], self.units)

        self.static_weights = self.add_weight(
            name='weights',
            shape=shape,
            initializer=self.weight_initializer,
            trainable=False
        )

        self.connections = self.add_weight(
            name='connections',
            shape=shape,
            initializer=self.connection_initializer,
            regularizer=self.connection_regularizer,
            constraint=self.connection_constraint
        )

        if self.use_bias:
            self.biases = self.add_weight(
                name='bias',
                shape=(self.units,),
                initializer=self.bias_initializer
            )

    ##################################################################################################################################
    def call(self, inputs):

        # Constrain the Input:
        if self.round_input:
            inputs = _round_with_identity_gradient(inputs)
        else:
            inputs = tf.keras.backend.in_train_phase(
                inputs,
                _round_with_identity_gradient(inputs)
            )

        # Connection Constraints:
        connections = self.connections

        if self.round_connections:
            connections = _round_with_identity_gradient(connections)
        else:
            connections = tf.keras.backend.in_train_phase(
                connections,
                _round_with_identity_gradient(connections)
            )

        # Clip connections:
        if self.clip_connections:
            connections = tf.keras.backend.clip(connections, 0, 1)
        else:
            connections = tf.keras.backend.in_train_phase(
                connections,
                tf.keras.backend.clip(connections, 0, 1)
            )

        # Multiply Connections with Weights:
        weighted_connections = connections * self.static_weights

        # Dot Product the Input with the Weighted Connections:
        output = tf.keras.backend.dot(inputs, weighted_connections)

        # Add biases if they are being used:
        if self.use_bias:

            # Constrain the biases first:
            if self.round_bias:
                biases = _round_with_identity_gradient(self.biases)
            else:
                biases = tf.keras.backend.in_train_phase(
                    self.biases,
                    _round_with_identity_gradient(self.biases)
                )

            output = tf.keras.backend.bias_add(
                output,
                biases,
                data_format='channels_last'
            )

        # Apply activation / Spike(s):
        output = tf.keras.backend.in_train_phase(
            self.activation(output),
            tf.dtypes.cast(
                tf.math.greater_equal(output, 0.0),
                tf.float32
            )
        )

        return output

    ##################################################################################################################################
    def compute_output_shape(self, input_shape):
        assert input_shape and len(input_shape) >= 2
        assert input_shape[-1]

        output_shape = list(input_shape)

        output_shape[-1] = self.units

        return tuple(output_shape)


######################################################################################################################################
# END CLASS : TEA

"""
This function returns a tensor of alternating 1s and -1s.
This is a basic re-implementation of IBM's own weight matrix initializations.

Argument:
    shape -- The shape of the weights to be initialized.

Keyword Arguments:
    dtype -- The data type to be used when initializing the weights.
             DEFAULT : [np.float32]
"""


def tea_weight_initializer(shape, dtype=np.float32):

    num_axons = shape[0]
    num_neurons = shape[1]

    if dtype == 'float32':
        dtype = np.float32

    ret_array = np.zeros(
        (int(num_axons), int(num_neurons)),
        dtype=dtype
    )

    for axon_num, axon in enumerate(ret_array):
        if axon_num % 2 == 0:
            for neuron in range(len(axon)):
                ret_array[axon_num][neuron] = 1
        else:
            for neuron in range(len(axon)):
                ret_array[axon_num][neuron] = -1

    return tf.convert_to_tensor(ret_array)
