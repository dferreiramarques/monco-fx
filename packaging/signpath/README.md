# Assinatura de código com SignPath

O workflow `Release` assina os plugins e o instalador com o SignPath quando a variável
`SIGNPATH_ORGANIZATION_ID` existe no repositório. Sem ela, a release sai sem assinatura, como antes.

## 1. Pedir o programa open source

Candidatura ao programa gratuito da SignPath Foundation: https://signpath.org (em *Apply*).
Requisitos principais: projeto open source com licença aprovada pela OSI (MIT serve), releases
públicas, builds em runners alojados pelo GitHub e a secção *Code signing policy* no README
da raiz (já lá está).

## 2. Configurar o projeto no SignPath

Depois de aprovado, em https://app.signpath.io:

1. Instalar a SignPath GitHub App neste repositório e ligar o *Trusted Build System* GitHub.com à organização.
2. Criar o projeto com o slug `monco-fx` e ligar-lhe o repositório.
3. Criar duas *artifact configurations* com estes slugs e colar o XML respetivo:
   - `plugins` → [plugins.xml](plugins.xml)
   - `installer` → [installer.xml](installer.xml)
4. A política de assinatura da Foundation chama-se normalmente `release-signing`. Se tiver outro nome, define-o
   na variável `SIGNPATH_POLICY_SLUG`.
5. Criar um utilizador de CI (ou um token de API) com permissão de *submitter* nessa política.

## 3. Configurar o GitHub

Em *Settings → Secrets and variables → Actions*:

| Tipo | Nome | Valor |
|---|---|---|
| Secret | `SIGNPATH_API_TOKEN` | token de API do SignPath |
| Variable | `SIGNPATH_ORGANIZATION_ID` | ID da organização (no SignPath, em *Settings*) |
| Variable (opcional) | `SIGNPATH_PROJECT_SLUG` | se não for `monco-fx` |
| Variable (opcional) | `SIGNPATH_POLICY_SLUG` | se não for `release-signing` |

## Como corre

1. Compila os plugins.
2. `tools/sign-stage.sh out` copia os 9 binários para `sign/plugins/` com extensão `.dll`
   (o SignPath só reconhece extensões PE conhecidas; `.vst3` e `.clap` não estão na lista).
3. 1.º pedido de assinatura (`plugins`). É preciso aprová-lo no SignPath; o workflow espera até 1 hora.
4. `tools/sign-stage.sh in` devolve os binários assinados a `bin/` com os nomes originais.
5. `NO_BUILD=1 tools/make-release.sh` gera os zips e o instalador com os plugins já assinados.
6. 2.º pedido de assinatura (`installer`), também aprovado no SignPath.
7. Recalcula `SHA256SUMS.txt` e publica a release.
