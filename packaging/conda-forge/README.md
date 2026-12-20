# conda-forge recipe

The recipe proposed to [conda-forge](https://conda-forge.org) through
[staged-recipes](https://github.com/conda-forge/staged-recipes), as `recipes/fimtrack/`. Unlike `recipe.yaml` at the top,
which builds the local folder, it downloads a release from GitHub.

To build it as conda-forge does (`pin/` holds a copy of conda-forge's
[global settings](https://github.com/conda-forge/conda-forge-pinning-feedstock/blob/main/recipe/conda_build_config.yaml)):

```bash
pixi exec rattler-build build -r packaging/conda-forge -m pin/conda_build_config.yaml -m packaging/conda-forge/conda_build_config.yaml
pixi exec conda-smithy recipe-lint --conda-forge packaging/conda-forge
```
