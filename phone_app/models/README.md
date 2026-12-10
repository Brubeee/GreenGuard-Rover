# Crop classifier and path guidance

This folder includes [model metadata](metadata.json), the source and runtime SHA-256 values, and preprocessing details. The original `best.pt` and its converted ONNX file have unresolved training-data provenance and redistribution terms. The public checkout includes the inference code and ONNX Runtime Web.

If you already have authorized access to the converted file, place it at `phone_app/models/greenguard_best_classifier.onnx` and compare its SHA-256 with `runtimeSha256` in the metadata. Add it before a full Android build to bundle it for personal use. Serve the phone app by following the [app instructions](../README.md). Notebook, manual count and path controls can be used without classifier weights.

This model suggests one whole-image class. The [green-region counting code](../plant-count.mjs) and [phone path estimator](../android_rover/web/row-guidance.mjs) use image-processing rules and need no weights.
