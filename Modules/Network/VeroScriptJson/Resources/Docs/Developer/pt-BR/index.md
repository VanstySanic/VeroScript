# Manutenção de JSON

A camada de dados mantém a semântica de DOM/texto/stream. Schema usa jsoncons 1.10.0 com o patch privado registrado e a biblioteca autônoma de regex/Unicode QuickJS-ng 0.17.0, sem um runtime JavaScript. Preserve os adaptadores numéricos exatos. O mapeamento nativo em C++ permanece independente do Core; o mapeamento de script pertence ao processador do módulo. Módulos pequenos de structs simples usam suporte gerado reduzido; imports, genéricos, herança, anotações, membros executáveis ou padrões complexos exigem o conjunto completo de suporte. Preserve a ordem de declaração, os escopos proprietários e as identidades de tipos fechados.

Compile a camada de dados a partir da entrada CMake do módulo. A integração na raiz usa VEROSCRIPT_BUILD_JSON; VEROSCRIPT_JSON_BUILD_BINDINGS controla compilações de registro estático e extensão dinâmica, e VEROSCRIPT_JSON_BUILD_SCHEMA (ON por padrão) controla o suporte à validação de JSON Schema enquanto exporta VEROSCRIPT_JSON_HAS_SCHEMA=1/0 em VeroScript::Json (JSON-02). Um SDK Core correspondente instalado pode fornecer bindings sem recompilar o Core. Consumidores usam VeroScript::Json, e COMPONENTS Bindings adiciona VeroScript::JsonBindings. O componente de instalação Bindings complementa o componente de dados e suas licenças; módulos dinâmicos são instalados em lib/veroscript/modules. Registre o código com uma identidade de implementação, não apenas com a versão do produto.

Consulte [Network: Propriedade de código-fonte — Compilação e registro de módulos nativos](../../../../../VeroScriptNetwork/Resources/Docs/Developer/pt-BR/index.md#network-execution-assembly).

Quando a execução for permitida, execute separadamente os testes de dados nativos, registro estático/dinâmico, consumidores de módulo-fonte e de biblioteca binária. VEROSCRIPT_JSON_SCHEMA_CORPUS seleciona a suíte fixada JSON Schema Test Suite, incluindo asserções de formato; casos de formato desconhecido usam modo de anotação. VEROSCRIPT_JSON_NORMALIZATION_CORPUS seleciona Unicode 17 NormalizationTest.txt; VEROSCRIPT_JSON_CORPUS seleciona JSONTestSuite. Baixe apenas por meio dos utilitários explícitos em Resources/Tools/Tests; compilações normais não baixam corpora. Registre as identidades reais de corpus/código-fonte/toolchain e os resultados reais. Contagens antigas de aprovação não certificam código atual, JIT/AOT, hosts nem alvos móveis ou de navegador.

Mantenha os catálogos json.json de todos os idiomas registrados, IDs e contagens de argumentos estáveis e o diretório instalado share/VeroScriptJson/Resources/Localization. O perfil de staging json substitui o perfil de destino em vez de sobrepô-lo cumulativamente. Gere tabelas Unicode com Resources/Tools/Unicode/generate_schema_unicode.py a partir de entradas fixadas; nenhum runtime Python se torna dependência do produto. Preserve avisos originais e inventários exatos de código-fonte.

```sh
cmake -S Modules/Network/VeroScriptJson -B build/json -DCMAKE_BUILD_TYPE=Release
cmake --build build/json --config Release
ctest --test-dir build/json -C Release --output-on-failure
cmake --install build/json --config Release --prefix /absolute/sdk
```

[Usuário](../../User/pt-BR/index.md) · [Padrões](../../../../../../../Resources/Docs/Standards/pt-BR/GENERAL.md)
