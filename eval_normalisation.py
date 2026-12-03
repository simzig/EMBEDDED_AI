import os
os.environ["TF_USE_LEGACY_KERAS"] = "1"
import numpy as np
import keras

model = keras.models.load_model("models/5dense-mnist-10class-finetuned.h5")
x = np.load("MNIST_xtest_NN_C2_16_10.npy").reshape(-1, 784)
y = np.argmax(np.load("MNIST_ytest_NN_C2_16_10.npy")[:100], 1)

print("entrees 0..1 :", np.mean(np.argmax(model.predict(x[:100], verbose=0), 1) == y))
print("entrees -0.5..0.5 :", np.mean(np.argmax(model.predict(x[:100] - 0.5, verbose=0), 1) == y))
