import os

def compilar_fontes_em_txt(pasta_raiz='.', nome_arquivo_saida='codigo_compilado.txt'):
    """
    Lê recursivamente os arquivos .cpp, .hpp, .json e Makefiles de uma pasta
    e agrupa seu conteúdo em um único arquivo de texto.

    :param pasta_raiz: A pasta inicial para a busca (padrão: pasta atual).
    :param nome_arquivo_saida: O nome do arquivo .txt que será gerado (padrão: codigo_compilado.txt).
    """
    # Define as extensões e nomes de arquivo que queremos encontrar
    arquivos_alvo = {
        'extensoes': ('.cpp', '.hpp', '.json'),
        'nomes_exatos': ('Makefile', 'makefile') # Busca por ambas as capitalizações
    }
    
    print(f"Iniciando a busca por arquivos em '{os.path.abspath(pasta_raiz)}'...")
    
    # Abre o arquivo de saída em modo de escrita ('w'). 
    # Isso garante que o arquivo seja criado do zero a cada execução.
    try:
        with open(nome_arquivo_saida, 'w', encoding='utf-8') as arquivo_saida:
            # os.walk percorre recursivamente a árvore de diretórios
            for diretorio_atual, subpastas, arquivos in os.walk(pasta_raiz):
                for nome_arquivo in arquivos:
                    # Verifica se o arquivo corresponde aos nossos critérios
                    if nome_arquivo.endswith(arquivos_alvo['extensoes']) or nome_arquivo in arquivos_alvo['nomes_exatos']:
                        
                        caminho_completo = os.path.join(diretorio_atual, nome_arquivo)
                        print(f"  -> Lendo arquivo: {caminho_completo}")
                        
                        try:
                            # Abre o arquivo encontrado para leitura
                            with open(caminho_completo, 'r', encoding='utf-8', errors='ignore') as arquivo_leitura:
                                conteudo = arquivo_leitura.read()
                            
                            # Escreve no arquivo de saída no formato desejado
                            arquivo_saida.write(f"{caminho_completo}:\n\n")
                            arquivo_saida.write(f"{conteudo}\n\n")
                            arquivo_saida.write("------------------------------\n\n")
                        
                        except Exception as e:
                            print(f"    [ERRO] Não foi possível ler o arquivo {caminho_completo}: {e}")

        print(f"\n✅ Processo concluído! Todos os arquivos foram compilados em '{nome_arquivo_saida}'.")

    except IOError as e:
        print(f"\n❌ [ERRO FATAL] Não foi possível criar ou escrever no arquivo de saída '{nome_arquivo_saida}': {e}")


# --- Para executar o script ---
if __name__ == "__main__":
    compilar_fontes_em_txt()